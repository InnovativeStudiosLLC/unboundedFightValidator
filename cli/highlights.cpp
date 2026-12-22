// fight-highlights: picks the fights worth watching. Plays one AI matchup over many seeds, scores each
// fight (see highlight.hpp) and lists the best. --emit writes each of them as a self-contained fight
// file (rules, kits and every input inline), so later tuning can't turn it into a different fight.
//
//   fight-highlights --matchup zeus:1 bia:2 [--seeds 2000] [--top 10] [--emit <dir>]
// Exit code 0 = done, 1 = a written fight didn't replay to the same result, 2 = bad input.

#include <algorithm>
#include <cstdio>
#include <exception>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "unbounded/highlight.hpp"
#include "unbounded/io.hpp"
#include "unbounded/validator.hpp"

namespace {

using ub::Int;
using ub::Json;

std::string arg(const std::vector<std::string>& a, const std::string& flag, const std::string& def = "") {
  auto it = std::find(a.begin(), a.end(), flag);
  return it != a.end() && it + 1 != a.end() ? *(it + 1) : def;
}

struct Pick {
  std::uint64_t seed = 0;
  Int frames = 0;
  std::string winner, how;
  ub::Highlight h;
};

// Best first; ties go to the lower seed, so the list doesn't depend on the thread count.
bool better(const Pick& x, const Pick& y) { return x.h.score != y.h.score ? x.h.score > y.h.score : x.seed < y.seed; }

Json readFile(const std::filesystem::path& p) {
  std::ifstream in(p);
  if (!in) throw std::runtime_error("Can't read " + p.string());
  return Json::parse(in);
}

// The matchup's fight file with the files it points at copied in.
Json selfContained(Json fight, const std::filesystem::path& root) {
  const std::filesystem::path base = root / "fixtures" / "fights";
  if (fight["rules"].is_string()) fight["rules"] = readFile(base / fight["rules"].get<std::string>());
  for (auto& f : fight["fighters"])
    if (f["kit"].is_string()) f["kit"] = readFile(base / f["kit"].get<std::string>());
  return fight;
}

std::string why(const Pick& p) {
  std::string s;
  auto add = [&](const std::string& t) { s += (s.empty() ? "" : ", ") + t; };
  if (p.h.deficit >= 15) add("came back from " + std::to_string(p.h.deficit) + " behind");
  if (p.h.leads >= 2) add(std::to_string(p.h.leads) + " lead changes");
  if (!p.winner.empty() && p.h.winnerHealth <= 25) add("won on " + std::to_string(p.h.winnerHealth) + "% health");
  for (const auto& [k, n] : p.h.events) add(std::to_string(n) + "× " + k);
  return s;
}

// What playback needs animated: every input each fighter used, by the kit's name for it.
void printMoves(const Json& fight, const std::vector<ub::Step>& steps) {
  for (const auto& f : fight["fighters"]) {
    const std::string id = f["id"].get<std::string>();
    ub::OrderedMap<Int> used;
    for (const auto& s : steps)
      if (s.actor && *s.actor == id && s.input != "—") used[s.input] += 1;
    std::cout << "\n  " << id << ":\n";
    for (const auto& [input, n] : used) {
      std::string name;
      for (const auto& m : f["kit"]["moves"])
        if (m.value("input", "") == input) name = m.value("name", "");
      std::cout << "    " << input << (name.empty() ? "" : " (" + name + ")") << " ×" << n << "\n";
    }
  }
}

}  // namespace

int main(int argc, char** argv) {
  const std::vector<std::string> args(argv + 1, argv + argc);
  auto has = [&](const std::string& f) { return std::find(args.begin(), args.end(), f) != args.end(); };
  std::vector<std::string> matchup;
  if (auto it = std::find(args.begin(), args.end(), "--matchup"); it != args.end())
    for (auto j = it + 1; j != args.end() && j->rfind("--", 0) != 0; ++j) matchup.push_back(*j);
  if (matchup.size() != 2 || has("--help")) {
    std::cout << "Usage: fight-highlights --matchup <kit>:<tier> <kit>:<tier> [--seeds 2000] [--first 1] [--top 10] [--threads N]\n"
                 "                        [--frames N] [--emit <dir>] [--moves] [--json] [--root <repo>]\n\n"
                 "Plays the matchup once per seed, scores how exciting each fight was and lists the best.\n"
                 "--emit writes each listed fight to <dir>/<a>-vs-<b>-seed-<N>.json, self-contained (fight-sim replays it).\n"
                 "--moves lists every input the top fight uses: the animation list for playing it back.\n"
                 "Exit code 0 = done, 1 = a written fight didn't replay to the same result, 2 = bad input.\n";
    return matchup.size() == 2 ? 0 : 2;
  }
  try {
    const std::filesystem::path root = arg(args, "--root", ".");
    const ub::Matchup m = ub::loadMatchup(root, matchup);
    const Int seeds = std::stoll(arg(args, "--seeds", "2000"));
    const std::uint64_t first = std::stoull(arg(args, "--first", "1"));
    const Int top = std::stoll(arg(args, "--top", "10"));
    const Int frames = std::stoll(arg(args, "--frames", std::to_string(m.loaded.rules.roundFrames.value_or(3600))));
    Int threads = std::stoll(arg(args, "--threads", std::to_string(std::max(1u, std::thread::hardware_concurrency()))));
    if (seeds < 1 || top < 1) throw std::runtime_error("--seeds and --top must be at least 1.");
    threads = std::clamp<Int>(threads, 1, seeds);

    ub::PlayOptions base;
    base.roundFrames = frames;
    auto playSeed = [&](std::uint64_t seed) {
      ub::PlayOptions o = base;
      o.seed = seed;
      return ub::play(m.loaded.fight, m.loaded.rules, m.loaded.kits, m.profiles, o);
    };

    std::vector<Pick> picks;
    Int skipped = 0;
    std::mutex lock;
    std::exception_ptr failed;
    std::vector<std::thread> pool;
    for (Int t = 0; t < threads; ++t) {
      pool.emplace_back([&, t] {
        try {
          for (Int i = t; i < seeds; i += threads) {
            const std::uint64_t seed = first + static_cast<std::uint64_t>(i);
            const ub::PlayResult r = playSeed(seed);
            const std::lock_guard<std::mutex> guard(lock);
            if (r.illegal > 0 || r.how == "stalled") ++skipped;  // never showcase a broken fight
            else picks.push_back(Pick{seed, r.frames, r.winner, r.how, ub::scoreHighlight(r)});
          }
        } catch (...) {
          const std::lock_guard<std::mutex> guard(lock);
          failed = std::current_exception();
        }
      });
    }
    for (auto& th : pool) th.join();
    if (failed) std::rethrow_exception(failed);
    std::sort(picks.begin(), picks.end(), better);
    if (static_cast<Int>(picks.size()) > top) picks.resize(static_cast<std::size_t>(top));

    const Json inlined = selfContained(m.fight, root);
    bool mismatch = false;
    std::vector<std::string> files;
    if (const std::string dir = arg(args, "--emit"); !dir.empty()) {
      std::filesystem::create_directories(dir);
      for (const Pick& p : picks) {
        const ub::PlayResult r = playSeed(p.seed);
        Json fight = inlined;
        fight["id"] = m.ids[0] + "-vs-" + m.ids[1] + "-seed-" + std::to_string(p.seed);
        fight["source"] = Json{{"generator", "fight-highlights"}, {"matchup", matchup}, {"seed", p.seed}, {"winner", p.winner}, {"score", p.h.score}};
        Json steps = Json::array();
        for (const auto& s : r.steps) steps.push_back(ub::stepToJson(s));
        fight["rounds"][0]["steps"] = steps;
        const std::filesystem::path path = std::filesystem::path(dir) / (fight["id"].get<std::string>() + ".json");
        std::ofstream(path) << fight.dump(2) << "\n";
        files.push_back(path.string());
        // Replay the file from disk and check it ends where the original did.
        const ub::Loaded back = ub::loadFight(path);
        const ub::Report replay = ub::validateFight(back.fight, back.rules, back.kits, ub::RunOptions{false, true});
        bool same = replay.errors.empty();
        for (const auto& [id, s] : r.report.final) {
          const ub::Snapshot* other = replay.final.find(id);
          same = same && other && other->health == s.health;
        }
        if (!same) {
          mismatch = true;
          std::cerr << "fight-highlights: " << path.string() << " does not replay to the same result\n";
        }
      }
    }

    if (has("--json")) {
      Json o = Json::object();
      o["matchup"] = matchup;
      o["firstSeed"] = first;
      o["seeds"] = seeds;
      o["skipped"] = skipped;
      Json list = Json::array();
      for (const Pick& p : picks) {
        Json events = Json::object();
        for (const auto& [k, n] : p.h.events) events[k] = n;
        list.push_back(Json{{"seed", p.seed}, {"score", p.h.score}, {"winner", p.winner}, {"how", p.how}, {"frames", p.frames},
                            {"winnerHealth", p.h.winnerHealth}, {"deficit", p.h.deficit}, {"leadChanges", p.h.leads},
                            {"quietFrames", p.h.quietFrames}, {"events", events}});
      }
      o["picks"] = list;
      std::cout << o.dump(2) << "\n";
    } else {
      std::cout << m.ids[0] << " (" << matchup[0] << ") vs. " << m.ids[1] << " (" << matchup[1] << "): best " << picks.size() << " of " << seeds
                << " fights" << (skipped ? " (" + std::to_string(skipped) + " broken ones skipped)" : "") << "\n\n";
      char buf[128];
      std::snprintf(buf, sizeof buf, "  %-6s %6s %-8s %6s  %s\n", "seed", "score", "winner", "length", "why");
      std::cout << buf;
      for (const Pick& p : picks) {
        std::snprintf(buf, sizeof buf, "  %-6llu %6lld %-8s %5.0fs  ", static_cast<unsigned long long>(p.seed), static_cast<long long>(p.h.score),
                      (p.winner.empty() ? std::string("draw") : p.winner).c_str(), static_cast<double>(p.frames) / 60);
        std::cout << buf << why(p) << "\n";
      }
      if (!files.empty()) std::cout << "\nWrote " << files.size() << " fight files to " << arg(args, "--emit") << "\n";
      if (has("--moves") && !picks.empty()) {
        std::cout << "\nMoves to animate for seed " << picks.front().seed << ":\n";
        printMoves(inlined, playSeed(picks.front().seed).steps);
      }
    }
    return mismatch ? 1 : 0;
  } catch (const std::exception& e) {
    std::cerr << "fight-highlights: " << e.what() << "\n";
    return 2;
  }
}
