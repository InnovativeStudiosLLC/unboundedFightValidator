// fight-archetypes: archetype testing. Plays every roster kit with every archetype profile against
// every other roster kit, the opponent always on the same control profile (baseline), and asks two
// questions:
//   1. Profile fit: does each kit win most when played as the archetype Notion says it is?
//   2. Kit fit: for each archetype, is the kit built for it the one that wins most when played that way?
// If a kit's tools fit its type, both should hold. A miss points at the kit or at the profile.
//
//   fight-archetypes [--roster fixtures/roster.json] [--kits zeus:1 bia:2 …] [--archetypes a b …]
//                    [--opponent baseline] [--seeds 1000] [--first 1] [--threads N] [--detail] [--json] [--root <repo>]
// Exit code 0 = done, 1 = the AI wrote an illegal step or a fight stalled, 2 = bad input.

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

#include "commands.hpp"
#include "unbounded/batch.hpp"
#include "unbounded/io.hpp"

namespace {

using ub::Int;
using ub::Json;
namespace fs = std::filesystem;

std::string arg(const std::vector<std::string>& a, const std::string& flag, const std::string& def = "") {
  auto it = std::find(a.begin(), a.end(), flag);
  return it != a.end() && it + 1 != a.end() ? *(it + 1) : def;
}
std::vector<std::string> list(const std::vector<std::string>& a, const std::string& flag) {
  std::vector<std::string> out;
  if (auto it = std::find(a.begin(), a.end(), flag); it != a.end())
    for (auto j = it + 1; j != a.end() && j->rfind("--", 0) != 0; ++j) out.push_back(*j);
  return out;
}
Json readJson(const fs::path& p) {
  std::ifstream in(p, std::ios::binary);
  if (!in) throw std::runtime_error("Can't read " + p.string());
  std::stringstream ss;
  ss << in.rdbuf();
  return Json::parse(ss.str());
}

std::pair<double, double> wilson(Int n, Int d) {
  if (d <= 0) return {0, 0};
  const double z = 1.959964, nn = static_cast<double>(d), p = static_cast<double>(n) / nn;
  const double centre = (p + z * z / (2 * nn)) / (1 + z * z / nn);
  const double half = z * std::sqrt(p * (1 - p) / nn + z * z / (4 * nn * nn)) / (1 + z * z / nn);
  return {100 * (centre - half), 100 * (centre + half)};
}
double rate(Int n, Int d) { return d > 0 ? 100.0 * static_cast<double>(n) / static_cast<double>(d) : 0.0; }

struct Entry { std::string kit, tier; std::vector<std::string> intended; };
struct Cell { Int wins = 0, fights = 0, illegal = 0, stalled = 0; };

std::string fmt(const char* f, double a) { char b[32]; std::snprintf(b, sizeof b, f, a); return b; }
std::string pad(std::string s, std::size_t w) { while (s.size() < w) s += ' '; return s; }
std::string lpad(std::string s, std::size_t w) { while (s.size() < w) s = ' ' + s; return s; }

}  // namespace

int fightArchetypes(const std::vector<std::string>& args, std::ostream& out) {
  auto has = [&](const char* f) { return std::find(args.begin(), args.end(), f) != args.end(); };
  if (has("--help")) {
    out << "Usage: fight-archetypes [--roster fixtures/roster.json] [--kits kit:tier …] [--archetypes a b …] [--opponent baseline]\n"
                 "                        [--seeds 1000] [--first 1] [--threads N] [--detail] [--json] [--root <repo>]\n";
    return 0;
  }
  try {
    const fs::path root = arg(args, "--root", ".");
    const Int seeds = std::stoll(arg(args, "--seeds", "1000"));
    const std::uint64_t first = std::stoull(arg(args, "--first", "1"));
    const std::string opponent = arg(args, "--opponent", "baseline");
    Int threads = std::stoll(arg(args, "--threads", std::to_string(std::max(1u, std::thread::hardware_concurrency()))));
    if (seeds < 1) throw std::runtime_error("--seeds must be at least 1.");
    threads = std::max<Int>(1, threads);

    // Roster: --kits, else fixtures/roster.json.
    std::vector<std::string> kitArgs = list(args, "--kits");
    if (kitArgs.empty()) {
      const Json r = readJson(root / arg(args, "--roster", "fixtures/roster.json"));
      for (const auto& k : r.at("kits")) kitArgs.push_back(k.at("kit").get<std::string>() + ":" + std::to_string(k.at("tier").get<long long>()));
    }
    if (kitArgs.size() < 2) throw std::runtime_error("Archetype runs need at least two kits.");
    std::vector<Entry> roster;
    for (const auto& e : kitArgs) {
      const auto c = e.find(':');
      if (c == std::string::npos || e.find('@') != std::string::npos) throw std::runtime_error("Kits look like zeus:1, got \"" + e + "\".");
      Entry en{e.substr(0, c), e.substr(c + 1), {}};
      const Json kit = readJson(root / "fixtures" / "kits" / (en.kit + ".json"));
      if (kit.contains("archetypes")) for (const auto& a : kit["archetypes"]) en.intended.push_back(a.get<std::string>());
      roster.push_back(std::move(en));
    }

    // Archetypes: --archetypes, else every profile in fixtures/profiles/archetypes but the opponent's.
    std::vector<std::string> archetypes = list(args, "--archetypes");
    if (archetypes.empty()) {
      for (const auto& f : fs::directory_iterator(root / "fixtures" / "profiles" / "archetypes"))
        if (f.path().extension() == ".json" && f.path().stem() != opponent) archetypes.push_back(f.path().stem().string());
      std::sort(archetypes.begin(), archetypes.end());
    }
    if (archetypes.empty()) throw std::runtime_error("No archetype profiles in fixtures/profiles/archetypes.");

    // Jobs: subject × archetype × opponent kit. Each is independent, so the totals don't depend on threads.
    struct Job { std::size_t s, a, o; };
    std::vector<Job> jobs;
    for (std::size_t s = 0; s < roster.size(); ++s)
      for (std::size_t a = 0; a < archetypes.size(); ++a)
        for (std::size_t o = 0; o < roster.size(); ++o)
          if (o != s) jobs.push_back({s, a, o});
    std::vector<Cell> results(jobs.size());
    std::vector<std::string> failures(static_cast<std::size_t>(threads));
    std::atomic<std::size_t> next{0};
    std::vector<std::thread> pool;
    for (Int t = 0; t < threads; ++t) {
      pool.emplace_back([&, t] {
        try {
          for (std::size_t i; (i = next++) < jobs.size();) {
            const Job& j = jobs[i];
            const Entry& sub = roster[j.s];
            const Entry& opp = roster[j.o];
            ub::Matchup m = ub::loadMatchup(root, {sub.kit + ":" + sub.tier + "@" + archetypes[j.a], opp.kit + ":" + opp.tier + "@" + opponent});
            ub::BatchOptions o;
            o.firstSeed = first;
            o.count = seeds;
            o.roundFrames = m.loaded.rules.roundFrames.value_or(3600);
            const ub::BatchResult r = ub::runBatch(m.loaded.fight, m.loaded.rules, m.loaded.kits, m.profiles, o);
            Cell& c = results[i];
            c.fights = r.fights;
            c.wins = r.fighters.find(m.ids[0]) ? r.fighters.find(m.ids[0])->wins : 0;
            c.illegal = r.illegalFights;
            c.stalled = r.stalled;
          }
        } catch (const std::exception& e) {
          failures[static_cast<std::size_t>(t)] = e.what();
          next = jobs.size();
        }
      });
    }
    for (auto& th : pool) th.join();
    for (const auto& f : failures) if (!f.empty()) throw std::runtime_error(f);

    // Pool over opponents: subject × archetype.
    std::vector<std::vector<Cell>> total(roster.size(), std::vector<Cell>(archetypes.size()));
    Int illegal = 0, stalled = 0;
    for (std::size_t i = 0; i < jobs.size(); ++i) {
      Cell& t = total[jobs[i].s][jobs[i].a];
      t.wins += results[i].wins;
      t.fights += results[i].fights;
      illegal += results[i].illegal;
      stalled += results[i].stalled;
    }
    auto idx = [&](const std::string& a) {
      auto it = std::find(archetypes.begin(), archetypes.end(), a);
      return it == archetypes.end() ? std::string::npos : static_cast<std::size_t>(it - archetypes.begin());
    };
    // A verdict holds when the intended cell's interval reaches the best cell's: the gap could be noise.
    auto profileVerdict = [&](std::size_t s, std::string& best, Int& rank, double& gap, bool& fits, bool& known) {
      std::size_t b = 0;
      for (std::size_t a = 1; a < archetypes.size(); ++a) if (total[s][a].wins * total[s][b].fights > total[s][b].wins * total[s][a].fights) b = a;
      best = archetypes[b];
      known = !roster[s].intended.empty() && idx(roster[s].intended[0]) != std::string::npos;
      if (!known) return;
      const std::size_t i = idx(roster[s].intended[0]);
      const double ri = rate(total[s][i].wins, total[s][i].fights);
      rank = 1;
      for (std::size_t a = 0; a < archetypes.size(); ++a) if (rate(total[s][a].wins, total[s][a].fights) > ri) ++rank;
      gap = rate(total[s][b].wins, total[s][b].fights) - ri;
      fits = wilson(total[s][i].wins, total[s][i].fights).second >= wilson(total[s][b].wins, total[s][b].fights).first;
    };

    if (has("--json")) {
      Json o = Json::object();
      o["seeds"] = seeds;
      o["firstSeed"] = first;
      o["opponentProfile"] = opponent;
      o["archetypes"] = archetypes;
      Json ks = Json::array();
      for (std::size_t s = 0; s < roster.size(); ++s) {
        Json k = Json::object();
        k["kit"] = roster[s].kit + ":" + roster[s].tier;
        k["intended"] = roster[s].intended;
        Json byA = Json::object();
        for (std::size_t a = 0; a < archetypes.size(); ++a) {
          Json byO = Json::object();
          for (std::size_t i = 0; i < jobs.size(); ++i)
            if (jobs[i].s == s && jobs[i].a == a) byO[roster[jobs[i].o].kit + ":" + roster[jobs[i].o].tier] = Json{{"wins", results[i].wins}, {"fights", results[i].fights}};
          byA[archetypes[a]] = Json{{"wins", total[s][a].wins}, {"fights", total[s][a].fights}, {"byOpponent", byO}};
        }
        k["results"] = byA;
        std::string best; Int rank = 0; double gap = 0; bool fits = false, known = false;
        profileVerdict(s, best, rank, gap, fits, known);
        k["bestArchetype"] = best;
        if (known) { k["intendedRank"] = rank; k["fits"] = fits; }
        ks.push_back(k);
      }
      o["kits"] = ks;
      o["illegalFights"] = illegal;
      o["stalled"] = stalled;
      out << o.dump(2) << "\n";
      return illegal > 0 || stalled > 0 ? 1 : 0;
    }

    const Int perCell = seeds * static_cast<Int>(roster.size() - 1);
    out << "Archetype fit: each kit played as each archetype against the other " << roster.size() - 1 << " kits on \"" << opponent
              << "\", " << seeds << " seeds each (" << perCell << " fights a cell). Win rate, pooled over opponents.\n\n";

    // 1. Profile fit.
    std::size_t kw = 6;
    for (const auto& e : roster) kw = std::max(kw, e.kit.size() + e.tier.size() + 1);
    out << "1. Profile fit: does each kit play best as its own archetype?  (* best, [ ] intended)\n\n  " << pad("kit", kw);
    for (const auto& a : archetypes) out << "  " << lpad(a, std::max<std::size_t>(a.size(), 8));
    out << "\n";
    Int misses = 0;
    std::vector<std::string> verdicts;
    for (std::size_t s = 0; s < roster.size(); ++s) {
      out << "  " << pad(roster[s].kit + ":" + roster[s].tier, kw);
      std::string best; Int rank = 0; double gap = 0; bool fits = false, known = false;
      profileVerdict(s, best, rank, gap, fits, known);
      for (std::size_t a = 0; a < archetypes.size(); ++a) {
        const bool intended = known && archetypes[a] == roster[s].intended[0];
        std::string v = fmt("%.1f", rate(total[s][a].wins, total[s][a].fights)) + (archetypes[a] == best ? "*" : " ");
        if (intended) v = "[" + v + "]"; else v = " " + v + " ";
        out << "  " << lpad(v, std::max<std::size_t>(archetypes[a].size(), 8));
      }
      out << "\n";
      std::string line = roster[s].kit + ": ";
      if (!known) line += "no intended archetype on the kit (add \"archetypes\"); plays best as " + best;
      else if (best == roster[s].intended[0]) line += "FITS. Best as " + best + ", its own archetype";
      else if (fits) line += "fits (within noise). Intended " + roster[s].intended[0] + " is #" + std::to_string(rank) + ", " + fmt("%.1f", gap) + " points behind " + best;
      else { line += "MISS. Intended " + roster[s].intended[0] + " is #" + std::to_string(rank) + " of " + std::to_string(archetypes.size()) + ", " + fmt("%.1f", gap) + " points behind " + best; ++misses; }
      if (known && roster[s].intended.size() > 1) {
        line += " (secondary";
        for (std::size_t i = 1; i < roster[s].intended.size(); ++i) {
          const std::size_t x = idx(roster[s].intended[i]);
          line += " " + roster[s].intended[i] + (x == std::string::npos ? " has no profile" : " " + fmt("%.1f%%", rate(total[s][x].wins, total[s][x].fights)));
        }
        line += ")";
      }
      verdicts.push_back(line);
    }
    out << "\n";
    for (const auto& v : verdicts) out << "  " << v << "\n";

    // 2. Kit fit.
    out << "\n2. Kit fit: played as each archetype, which kit wins most? A kit built for the archetype should top its column.\n\n";
    for (std::size_t a = 0; a < archetypes.size(); ++a) {
      std::vector<std::size_t> order(roster.size());
      for (std::size_t s = 0; s < roster.size(); ++s) order[s] = s;
      std::stable_sort(order.begin(), order.end(), [&](std::size_t x, std::size_t y) { return rate(total[x][a].wins, total[x][a].fights) > rate(total[y][a].wins, total[y][a].fights); });
      out << "  " << pad(archetypes[a], 16);
      for (std::size_t r = 0; r < order.size(); ++r) {
        const std::size_t s = order[r];
        const bool built = !roster[s].intended.empty() && roster[s].intended[0] == archetypes[a];
        out << (r ? ", " : "") << (built ? "[" : "") << roster[s].kit << " " << fmt("%.1f", rate(total[s][a].wins, total[s][a].fights)) << (built ? "]" : "");
      }
      out << "\n";
    }

    if (has("--detail")) {
      out << "\n3. By opponent (subject's win rate)\n";
      for (std::size_t s = 0; s < roster.size(); ++s) {
        out << "\n  " << roster[s].kit << ":" << roster[s].tier << "\n    " << pad("as", 16);
        for (std::size_t o = 0; o < roster.size(); ++o) if (o != s) out << "  " << lpad("vs " + roster[o].kit, 12);
        out << "\n";
        for (std::size_t a = 0; a < archetypes.size(); ++a) {
          out << "    " << pad(archetypes[a], 16);
          for (std::size_t i = 0; i < jobs.size(); ++i)
            if (jobs[i].s == s && jobs[i].a == a) out << "  " << lpad(fmt("%.1f%%", rate(results[i].wins, results[i].fights)), 12);
          out << "\n";
        }
      }
    }

    out << "\n" << misses << " kit(s) play better as another archetype. illegal " << illegal << ", stalled " << stalled << "\n";
    return illegal > 0 || stalled > 0 ? 1 : 0;
  } catch (const std::exception& e) {
    std::cerr << "fight-archetypes: " << e.what() << "\n";
    return 2;
  }
}

#ifndef UB_NO_MAIN
int main(int argc, char** argv) {
  const std::vector<std::string> args(argv + 1, argv + argc);
  return fightArchetypes(args, std::cout);
}
#endif
