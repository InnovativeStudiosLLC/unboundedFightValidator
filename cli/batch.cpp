// fight-batch: Phase 4. Plays one AI matchup over many seeds with the ledger off and reports the
// balance numbers: win rates (with a 95% Wilson interval), how fights end, fight length, damage, and
// which inputs each fighter used. Seeds are split across threads; the totals don't depend on the
// thread count.
//
//   fight-batch --matchup zeus:1 bia:2 [--seeds 1000] [--first 1] [--threads N] [--frames 3600]
//               [--json] [--root <repo>]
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

}  // namespace

int main(int argc, char** argv) {
  const std::vector<std::string> args(argv + 1, argv + argc);
  auto has = [&](const std::string& f) { return std::find(args.begin(), args.end(), f) != args.end(); };
  std::vector<std::string> matchup;
  if (auto it = std::find(args.begin(), args.end(), "--matchup"); it != args.end())
    for (auto j = it + 1; j != args.end() && j->rfind("--", 0) != 0; ++j) matchup.push_back(*j);
  if (matchup.size() != 2 || has("--help")) {
    std::cout << "Usage: fight-batch --matchup <kit>:<tier> <kit>:<tier> [--seeds 1000] [--first 1] [--threads N] [--frames N] [--json] [--root <repo>]\n\n"
                 "Plays the matchup once per seed (seeds first .. first+seeds-1) with the ledger off and reports win\n"
                 "rates, endings, fight length, damage and input usage. Same seeds, same totals, any thread count.\n"
                 "Exit code 0 = done, 1 = an illegal AI step or a stalled fight, 2 = bad input.\n";
    return matchup.size() == 2 ? 0 : 2;
  }
  try {
    const std::filesystem::path root = arg(args, "--root", ".");
    const ub::Matchup m = ub::loadMatchup(root, matchup);
    const Int seeds = std::stoll(arg(args, "--seeds", "1000"));
    const std::uint64_t first = std::stoull(arg(args, "--first", "1"));
    const Int frames = std::stoll(arg(args, "--frames", std::to_string(m.loaded.rules.roundFrames.value_or(3600))));
    Int threads = std::stoll(arg(args, "--threads", std::to_string(std::max(1u, std::thread::hardware_concurrency()))));
    if (seeds < 1) throw std::runtime_error("--seeds must be at least 1.");
    threads = std::clamp<Int>(threads, 1, seeds);

    // Contiguous seed ranges, one per thread, merged back in seed order (so output is identical).
    const auto t0 = std::chrono::steady_clock::now();
    std::vector<ub::BatchResult> parts(static_cast<std::size_t>(threads));
    std::vector<std::thread> pool;
    std::vector<std::string> failures(static_cast<std::size_t>(threads));
    Int next = 0;
    for (Int t = 0; t < threads; ++t) {
      const Int n = seeds / threads + (t < seeds % threads ? 1 : 0);
      ub::BatchOptions o;
      o.firstSeed = first + static_cast<std::uint64_t>(next);
      o.count = n;
      o.roundFrames = frames;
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
    const double secs = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();

    if (has("--json")) {
      Json o = Json::object();
      o["matchup"] = matchup;
      o["firstSeed"] = first;
      o["fights"] = r.fights;
      o["roundFrames"] = frames;
      o["draws"] = r.draws;
      o["stalled"] = r.stalled;
      o["illegalFights"] = r.illegalFights;
      o["illegalSeeds"] = r.illegalSeeds;
      o["frames"] = Json{{"sum", r.framesSum}, {"min", r.framesMin}, {"max", r.framesMax}};
      o["stepsSum"] = r.stepsSum;
      Json fs = Json::object();
      for (const auto& [id, t] : r.fighters) {
        Json inputs = Json::object();
        for (const auto& [k, n] : byCount(t.inputs)) inputs[k] = n;
        fs[id] = Json{{"wins", t.wins}, {"koWins", t.koWins}, {"timeoutWins", t.timeoutWins}, {"healthLeftOnWin", t.healthLeftOnWin},
                      {"damageDealt", t.damageDealt}, {"inputs", inputs}};
      }
      o["fighters"] = fs;
      Json prov = Json::object();
      for (const auto& [k, n] : r.provisional) prov[k] = n;
      o["provisionalDefaults"] = prov;
      std::cout << o.dump(2) << "\n";  // no timing: same seeds, same bytes
    } else {
      char buf[256];
      std::cout << m.ids[0] << " (" << matchup[0] << ") vs. " << m.ids[1] << " (" << matchup[1] << "), seeds " << first << "–"
                << first + static_cast<std::uint64_t>(seeds) - 1 << ", " << frames << "f time-out\n\n";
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
