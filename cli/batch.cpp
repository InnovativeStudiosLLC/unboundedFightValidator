// fight-batch: Phase 4. Plays one AI matchup over many seeds with the ledger off and reports the
// balance numbers: win rates (with a 95% Wilson interval), how fights end, fight length, damage, and
// which inputs each fighter used. Seeds are split across threads; the totals don't depend on the
// thread count.
//
//   fight-batch --matchup zeus:1 bia:2 [--seeds 1000] [--first 1] [--threads N] [--frames 3600]
//               [--set bia.profile.neutral.walk=30 …] [--sweep bia.kit.movement.ratings.range=4,6,8]
//               [--json] [--root <repo>]
// --set changes one value before loading (repeatable). --sweep runs the batch once per value and
// prints the win rates side by side.
// Exit code 0 = done, 1 = the AI wrote an illegal step or a fight stalled, 2 = bad input.

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <iostream>
#include <string>
#include <thread>
#include <vector>

#include "unbounded/batch.hpp"
#include "unbounded/io.hpp"
#include "unbounded/mes.hpp"

namespace {

using ub::Int;
using ub::Json;

std::string arg(const std::vector<std::string>& a, const std::string& flag, const std::string& def = "") {
  auto it = std::find(a.begin(), a.end(), flag);
  return it != a.end() && it + 1 != a.end() ? *(it + 1) : def;
}

// Percent with one decimal.
std::string pct(Int n, Int d) {
  char buf[32];
  std::snprintf(buf, sizeof buf, "%.1f%%", d > 0 ? 100.0 * static_cast<double>(n) / static_cast<double>(d) : 0.0);
  return buf;
}

// 95% Wilson score interval for n successes in d trials, in percent.
std::pair<double, double> wilson(Int n, Int d) {
  if (d <= 0) return {0, 0};
  const double z = 1.959964, nn = static_cast<double>(d), p = static_cast<double>(n) / nn;
  const double centre = (p + z * z / (2 * nn)) / (1 + z * z / nn);
  const double half = z * std::sqrt(p * (1 - p) / nn + z * z / (4 * nn * nn)) / (1 + z * z / nn);
  return {100 * (centre - half), 100 * (centre + half)};
}

double avg(Int sum, Int n) { return n > 0 ? static_cast<double>(sum) / static_cast<double>(n) : 0.0; }

std::vector<std::pair<std::string, Int>> byCount(const ub::OrderedMap<Int>& m) {
  std::vector<std::pair<std::string, Int>> v(m.begin(), m.end());
  std::stable_sort(v.begin(), v.end(), [](const auto& a, const auto& b) { return a.second > b.second; });
  return v;
}

std::vector<std::pair<std::string, ub::MoveDamage>> byDamage(const ub::OrderedMap<ub::MoveDamage>& m) {
  std::vector<std::pair<std::string, ub::MoveDamage>> v(m.begin(), m.end());
  std::stable_sort(v.begin(), v.end(), [](const auto& a, const auto& b) { return a.second.damage > b.second.damage; });
  return v;
}

struct Run {
  std::uint64_t first = 1;
  Int seeds = 1000, frames = 3600, threads = 1;
};

// Contiguous seed ranges, one per thread, merged back in seed order (so output is identical).
ub::BatchResult runAll(const ub::Matchup& m, const Run& run) {
  const Int threads = std::clamp<Int>(run.threads, 1, run.seeds);
  std::vector<ub::BatchResult> parts(static_cast<std::size_t>(threads));
  std::vector<std::thread> pool;
  std::vector<std::string> failures(static_cast<std::size_t>(threads));
  Int next = 0;
  for (Int t = 0; t < threads; ++t) {
    const Int n = run.seeds / threads + (t < run.seeds % threads ? 1 : 0);
    ub::BatchOptions o;
    o.firstSeed = run.first + static_cast<std::uint64_t>(next);
    o.count = n;
    o.roundFrames = run.frames;
    next += n;
    const auto ti = static_cast<std::size_t>(t);
    pool.emplace_back([&, o, ti] {
      try {
        parts[ti] = ub::runBatch(m.loaded.fight, m.loaded.rules, m.loaded.kits, m.profiles, o);
      } catch (const std::exception& e) {
        failures[ti] = e.what();
      }
    });
  }
  for (auto& th : pool) th.join();
  for (const auto& f : failures) if (!f.empty()) throw std::runtime_error(f);
  ub::BatchResult r;
  for (const auto& p : parts) ub::merge(r, p);
  return r;
}

Json fightersJson(const ub::BatchResult& r) {
  Json fs = Json::object();
  for (const auto& [id, t] : r.fighters) {
    Json inputs = Json::object();
    for (const auto& [k, n] : byCount(t.inputs)) inputs[k] = n;
    Json dmg = Json::object();
    for (const auto& [k, d] : byDamage(t.damageBy)) dmg[k] = Json{{"damage", d.damage}, {"hits", d.hits}};
    fs[id] = Json{{"wins", t.wins}, {"koWins", t.koWins}, {"timeoutWins", t.timeoutWins}, {"healthLeftOnWin", t.healthLeftOnWin},
                  {"damageDealt", t.damageDealt}, {"inputs", inputs}, {"damageBy", dmg}};
  }
  return fs;
}

// Everything but the matchup header: same keys, same order as before sweeps existed.
void totalsJson(Json& o, const ub::BatchResult& r) {
  o["fights"] = r.fights;
  o["draws"] = r.draws;
  o["stalled"] = r.stalled;
  o["illegalFights"] = r.illegalFights;
  o["illegalSeeds"] = r.illegalSeeds;
  o["frames"] = Json{{"sum", r.framesSum}, {"min", r.framesMin}, {"max", r.framesMax}};
  o["stepsSum"] = r.stepsSum;
  o["fighters"] = fightersJson(r);
  Json prov = Json::object();
  for (const auto& [k, n] : r.provisional) prov[k] = n;
  o["provisionalDefaults"] = prov;
}

std::string winCell(const ub::BatchResult& r, const std::string& id) {
  const ub::FighterTally* t = r.fighters.find(id);
  const Int w = t ? t->wins : 0;
  const auto [lo, hi] = wilson(w, r.fights);
  char buf[64];
  std::snprintf(buf, sizeof buf, "%6s (%4.1f–%4.1f)", pct(w, r.fights).c_str(), lo, hi);
  return buf;
}

// Pads to `width` characters (not bytes: the en dash is three).
std::string pad(const std::string& s, std::size_t width) {
  std::size_t chars = 0;
  for (const char c : s) if ((static_cast<unsigned char>(c) & 0xC0) != 0x80) ++chars;
  return chars >= width ? s : s + std::string(width - chars, ' ');
}

std::vector<std::string> splitCommas(const std::string& s) {
  std::vector<std::string> out;
  std::size_t at = 0;
  while (true) {
    const std::size_t c = s.find(',', at);
    out.push_back(s.substr(at, c == std::string::npos ? std::string::npos : c - at));
    if (c == std::string::npos) break;
    at = c + 1;
  }
  return out;
}

}  // namespace

int main(int argc, char** argv) {
  const std::vector<std::string> args(argv + 1, argv + argc);
  auto has = [&](const std::string& f) { return std::find(args.begin(), args.end(), f) != args.end(); };
  std::vector<std::string> matchup;
  if (auto it = std::find(args.begin(), args.end(), "--matchup"); it != args.end())
    for (auto j = it + 1; j != args.end() && j->rfind("--", 0) != 0; ++j) matchup.push_back(*j);
  if (matchup.size() != 2 || has("--help")) {
    std::cout << "Usage: fight-batch --matchup <kit>:<tier> <kit>:<tier> [--seeds 1000] [--first 1] [--threads N] [--frames N]\n"
                 "                   [--set <path>=<value> …] [--sweep <path>=<a>,<b>,…] [--spacing N] [--json] [--root <repo>]\n\n"
                 "Plays the matchup once per seed (seeds first .. first+seeds-1) with the ledger off and reports win\n"
                 "rates, endings, fight length, damage by move and input usage. Same seeds, same totals, any thread count.\n\n"
                 "--set changes one value before loading (repeatable). --sweep plays the whole batch once per value.\n"
                 "Paths: <fighter>.profile.<key…> (AI profile), <fighter>.kit.<key…> or <fighter>.movement.<key…> (kit),\n"
                 "rules.<key…>. For example: bia.profile.neutral.walk=30, bia.movement.ratings.sidestep=5.\n\n"
                 "--spacing N makes both fighters play the range and react to N% of slow strikes (try 60).\n\n"
                 "Exit code 0 = done, 1 = an illegal AI step or a stalled fight, 2 = bad input.\n";
    return matchup.size() == 2 ? 0 : 2;
  }
  try {
    const std::filesystem::path root = arg(args, "--root", ".");
    std::vector<ub::Override> sets;
    for (std::size_t i = 0; i + 1 < args.size(); ++i)
      if (args[i] == "--set") sets.push_back(ub::parseOverride(args[i + 1]));
    std::string sweepPath;
    std::vector<std::string> sweepValues;
    if (has("--sweep")) {
      const ub::Override s = ub::parseOverride(arg(args, "--sweep"));
      sweepPath = s.path;
      sweepValues = splitCommas(arg(args, "--sweep").substr(sweepPath.size() + 1));
    }
    // --spacing N: both fighters play the range. Whoever is out-ranged closes in or steps, whoever
    // out-ranges keeps them out, and each reacts to N% of slow strikes. Tables are provisional.
    if (has("--spacing")) {
      const Int rate = std::stoll(arg(args, "--spacing", "60"));
      if (rate < 0 || rate > 100) throw std::runtime_error("--spacing takes a reaction rate from 0 to 100.");
      std::vector<ub::Override> spaced;
      for (const auto& id : ub::loadMatchup(root, matchup).ids) {
        spaced.push_back({id + ".profile.outranged", Json{{"walk", 40}, {"sidestep", 30}, {"block", 25}}});
        spaced.push_back({id + ".profile.outranging", Json{{"attack", 50}, {"stance", 20}, {"backdash", 15}, {"block", 10}, {"walk", 5}}});
        spaced.push_back({id + ".profile.reactRate", Json(rate)});
      }
      sets.insert(sets.begin(), spaced.begin(), spaced.end());  // an explicit --set still wins
    }
    const ub::Matchup m = ub::loadMatchup(root, matchup, sets);
    Run run;
    run.seeds = std::stoll(arg(args, "--seeds", "1000"));
    run.first = std::stoull(arg(args, "--first", "1"));
    run.frames = std::stoll(arg(args, "--frames", std::to_string(m.loaded.rules.roundFrames.value_or(3600))));
    run.threads = std::stoll(arg(args, "--threads", std::to_string(std::max(1u, std::thread::hardware_concurrency()))));
    if (run.seeds < 1) throw std::runtime_error("--seeds must be at least 1.");
    Json setsJson = Json::object();
    for (const auto& s : sets) setsJson[s.path] = s.value;

    if (!sweepPath.empty()) {
      std::vector<Json> values;
      std::vector<ub::BatchResult> results;
      const auto t0 = std::chrono::steady_clock::now();
      for (const auto& v : sweepValues) {
        std::vector<ub::Override> all = sets;
        all.push_back(ub::parseOverride(sweepPath + "=" + v));
        values.push_back(all.back().value);
        results.push_back(runAll(ub::loadMatchup(root, matchup, all), run));
      }
      const double secs = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
      bool bad = false;
      for (const auto& r : results) bad = bad || r.illegalFights > 0 || r.stalled > 0;
      if (has("--json")) {
        Json o = Json::object();
        o["matchup"] = matchup;
        o["firstSeed"] = run.first;
        o["seeds"] = run.seeds;
        o["roundFrames"] = run.frames;
        if (!sets.empty()) o["set"] = setsJson;
        Json points = Json::array();
        for (std::size_t i = 0; i < results.size(); ++i) {
          Json p = Json::object();
          p["value"] = values[i];
          totalsJson(p, results[i]);
          points.push_back(p);
        }
        o["sweep"] = Json{{"path", sweepPath}, {"points", points}};
        std::cout << o.dump(2) << "\n";
      } else {
        char buf[256];
        std::cout << m.ids[0] << " (" << matchup[0] << ") vs. " << m.ids[1] << " (" << matchup[1] << "), seeds " << run.first << "–"
                  << run.first + static_cast<std::uint64_t>(run.seeds) - 1 << " at each value, " << run.frames << "f time-out\n";
        for (const auto& s : sets) std::cout << "  set " << s.path << " = " << s.value.dump() << "\n";
        std::cout << "\n  Sweep " << sweepPath << "\n\n";
        std::snprintf(buf, sizeof buf, "    %-10s %-24s %-24s %9s %8s %8s %7s\n", "value", (m.ids[0] + " wins (95% CI)").c_str(), (m.ids[1] + " wins (95% CI)").c_str(),
                      "avg len", ("dmg " + m.ids[0]).substr(0, 8).c_str(), ("dmg " + m.ids[1]).substr(0, 8).c_str(), "illegal");
        std::cout << buf;
        for (std::size_t i = 0; i < results.size(); ++i) {
          const ub::BatchResult& r = results[i];
          const std::string v = values[i].is_string() ? values[i].get<std::string>() : values[i].dump();
          std::snprintf(buf, sizeof buf, "    %-10s %s %s %8.0ff %8.1f %8.1f %7lld\n", v.c_str(), pad(winCell(r, m.ids[0]), 24).c_str(), pad(winCell(r, m.ids[1]), 24).c_str(),
                        avg(r.framesSum, r.fights), avg(r.fighters.find(m.ids[0])->damageDealt, r.fights), avg(r.fighters.find(m.ids[1])->damageDealt, r.fights),
                        static_cast<long long>(r.illegalFights));
          std::cout << buf;
        }
        std::snprintf(buf, sizeof buf, "\n%lld fights in %.2f s (%lld threads)\n", static_cast<long long>(run.seeds) * static_cast<long long>(results.size()), secs,
                      static_cast<long long>(std::clamp<Int>(run.threads, 1, run.seeds)));
        std::cout << buf;
      }
      return bad ? 1 : 0;
    }

    const auto t0 = std::chrono::steady_clock::now();
    const ub::BatchResult r = runAll(m, run);
    const double secs = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    const std::uint64_t first = run.first;
    const Int seeds = run.seeds, frames = run.frames, threads = std::clamp<Int>(run.threads, 1, run.seeds);

    if (has("--json")) {
      Json o = Json::object();
      o["matchup"] = matchup;
      o["firstSeed"] = first;
      if (!sets.empty()) o["set"] = setsJson;
      o["fights"] = r.fights;
      o["roundFrames"] = frames;
      Json rest = Json::object();
      totalsJson(rest, r);
      for (auto it = rest.begin(); it != rest.end(); ++it) if (it.key() != "fights") o[it.key()] = it.value();
      std::cout << o.dump(2) << "\n";  // no timing: same seeds, same bytes
    } else {
      char buf[256];
      std::cout << m.ids[0] << " (" << matchup[0] << ") vs. " << m.ids[1] << " (" << matchup[1] << "), seeds " << first << "–"
                << first + static_cast<std::uint64_t>(seeds) - 1 << ", " << frames << "f time-out\n";
      for (const auto& s : sets) std::cout << "  set " << s.path << " = " << s.value.dump() << "\n";
      std::cout << "\n";
      for (const auto& [id, t] : r.fighters) {
        const auto [lo, hi] = wilson(t.wins, r.fights);
        std::snprintf(buf, sizeof buf, "  %-8s wins %6s  (95%% CI %4.1f–%4.1f%%)  KO %lld, time-out %lld, avg health left on a win %.1f, avg damage dealt %.1f\n",
                      id.c_str(), pct(t.wins, r.fights).c_str(), lo, hi, static_cast<long long>(t.koWins), static_cast<long long>(t.timeoutWins),
                      avg(t.healthLeftOnWin, t.wins), avg(t.damageDealt, r.fights));
        std::cout << buf;
      }
      std::snprintf(buf, sizeof buf, "  draws %lld, stalled %lld, illegal %lld\n\n", static_cast<long long>(r.draws), static_cast<long long>(r.stalled),
                    static_cast<long long>(r.illegalFights));
      std::cout << buf;
      std::snprintf(buf, sizeof buf, "  Length: avg %.0ff (%.1f s), min %lldf, max %lldf; avg %.1f steps\n\n", avg(r.framesSum, r.fights), avg(r.framesSum, r.fights) / 60,
                    static_cast<long long>(r.framesMin), static_cast<long long>(r.framesMax), avg(r.stepsSum, r.fights));
      std::cout << buf;
      for (const auto& [id, t] : r.fighters) {
        Int total = 0;
        for (const auto& [k, n] : t.inputs) total += n;
        std::cout << "  " << id << " inputs (" << total << "):";
        int shown = 0;
        for (const auto& [k, n] : byCount(t.inputs)) {
          if (shown++ == 12) { std::cout << " …"; break; }
          std::cout << " " << k << " " << pct(n, total) << ";";
        }
        std::cout << "\n";
      }
      const ub::MesRules mesRules = ub::loadMesRules(root);
      for (const auto& [id, t] : r.fighters) {
        if (t.damageBy.empty()) continue;
        Int tier = 0;
        for (const auto& e : m.loaded.fight.fighters) if (e.id == id) tier = e.tier;
        const ub::MesReport mes = ub::scoreKit(*m.loaded.kits.find(id), tier, m.loaded.rules, mesRules);
        std::cout << "\n  " << id << " damage by move (" << t.damageDealt << " in all):\n";
        std::snprintf(buf, sizeof buf, "    %-16s %7s %6s %8s %7s %9s %6s\n", "input", "share", "hits", "per hit", "uses", "hit rate", "MES");
        std::cout << buf;
        int shown = 0;
        for (const auto& [k, d] : byDamage(t.damageBy)) {
          if (shown++ == 10) { std::cout << "    …\n"; break; }
          const Int* uses = t.inputs.find(k);
          const std::string rate = uses ? pct(d.hits, *uses) : std::string("—");
          const auto scored = std::find_if(mes.moves.begin(), mes.moves.end(), [&](const ub::MesScore& s) { return s.input == k; });
          char score[16] = "—";
          if (scored != mes.moves.end()) std::snprintf(score, sizeof score, "%.1f", scored->total);
          std::snprintf(buf, sizeof buf, "    %-16s %7s %6lld %8.1f %7s %9s %6s\n", k.c_str(), pct(d.damage, t.damageDealt).c_str(), static_cast<long long>(d.hits),
                        avg(d.damage, d.hits), uses ? std::to_string(*uses).c_str() : "—", rate.c_str(), score);
          std::cout << buf;
        }
      }
      if (!r.illegalSeeds.empty()) {
        std::cout << "\nILLEGAL AI STEPS in seeds:";
        for (std::size_t i = 0; i < r.illegalSeeds.size() && i < 10; ++i) std::cout << " " << r.illegalSeeds[i];
        std::cout << "  (replay: fight-play --matchup " << matchup[0] << " " << matchup[1] << " --seed N)\n";
      }
      if (!r.provisional.empty()) {
        std::cout << "\nPROVISIONAL AI DEFAULTS USED\n";
        for (const auto& [k, n] : r.provisional) std::cout << "  " << n << "× " << k << "\n";
      }
      std::snprintf(buf, sizeof buf, "\n%lld fights in %.2f s (%.2f ms a fight, %lld threads)\n", static_cast<long long>(r.fights), secs,
                    1000 * secs / static_cast<double>(r.fights), static_cast<long long>(threads));
      std::cout << buf;
    }
    return r.illegalFights > 0 || r.stalled > 0 ? 1 : 0;
  } catch (const std::exception& e) {
    std::cerr << "fight-batch: " << e.what() << "\n";
    return 2;
  }
}
