// fight-play: Phase 3. Two fighters pick their own moves (rule-based profiles, seeded RNG) and play
// one round to a KO or a time-out. The AI's inputs go through the same engine as a choreographed
// fight, and --emit writes them as a fight file that fight-validate replays.
//
//   fight-play --matchup zeus:1 bia:2 [--seed 42] [--json] [--no-ledger] [--emit out.json]
//              [--frames 3600] [--root <repo>]
// Exit code 0 = a result, 1 = the AI wrote an illegal step or the fight stalled, 2 = bad input.

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

#include "unbounded/ai.hpp"
#include "unbounded/io.hpp"
#include "unbounded/validator.hpp"

namespace {

using ub::Json;

Json readJson(const std::filesystem::path& p) {
  std::ifstream in(p, std::ios::binary);
  if (!in) throw std::runtime_error("Can't read " + p.string());
  std::stringstream ss;
  ss << in.rdbuf();
  return Json::parse(ss.str());
}

std::string arg(const std::vector<std::string>& a, const std::string& flag, const std::string& def = "") {
  auto it = std::find(a.begin(), a.end(), flag);
  return it != a.end() && it + 1 != a.end() ? *(it + 1) : def;
}

}  // namespace

int main(int argc, char** argv) {
  const std::vector<std::string> args(argv + 1, argv + argc);
  auto has = [&](const std::string& f) { return std::find(args.begin(), args.end(), f) != args.end(); };
  std::vector<std::string> matchup;
  if (auto it = std::find(args.begin(), args.end(), "--matchup"); it != args.end())
    for (auto j = it + 1; j != args.end() && j->rfind("--", 0) != 0; ++j) matchup.push_back(*j);
  if (matchup.size() != 2 || has("--help")) {
    std::cout << "Usage: fight-play --matchup <kit>:<tier> <kit>:<tier> [--seed N] [--json] [--no-ledger] [--emit out.json] [--frames N] [--root <repo>]\n\n"
                 "Two fighters pick their own moves from fixtures/profiles/<kit>.json and play one round to a KO or a\n"
                 "time-out. Same seed, same fight. --emit writes the AI's inputs as a fight file for fight-validate.\n"
                 "Exit code 0 = a result, 1 = an illegal AI step or a stalled fight, 2 = bad input.\n";
    return matchup.size() == 2 ? 0 : 2;
  }
  try {
    const std::filesystem::path root = arg(args, "--root", ".");
    const std::filesystem::path fights = root / "fixtures" / "fights";
    Json fight = Json::object();
    fight["schemaVersion"] = 1;
    fight["id"] = "play";
    fight["status"] = "AI";
    fight["rules"] = "../rules/universal.json";
    fight["roundMode"] = "phases";
    {
      // 1-D distance (Jacob, 2026-12-20): fighters start match.startDistance apart.
      const Json rules = readJson(fights / "../rules/universal.json");
      fight["distance"] = rules.contains("match") && rules["match"].contains("startDistance") ? rules["match"]["startDistance"].get<long long>() : 2000;
    }
    fight["fighters"] = Json::array();
    std::vector<std::string> ids;
    for (const auto& m : matchup) {
      const auto colon = m.find(':');
      if (colon == std::string::npos) throw std::runtime_error("Matchup entries look like zeus:1, got \"" + m + "\".");
      const std::string kit = m.substr(0, colon);
      std::string id = kit;
      if (std::find(ids.begin(), ids.end(), id) != ids.end()) id += "2";  // mirror matches
      ids.push_back(id);
      fight["fighters"].push_back(Json{{"id", id}, {"kit", "../kits/" + kit + ".json"}, {"tier", std::stoll(m.substr(colon + 1))},
                                       {"start", Json{{"health", 100}, {"guard", 100}, {"exhaustion", 0}}}});
    }
    fight["title"] = ids[0] + " vs. " + ids[1] + " (AI)";
    // No positions yet: a plain floor, cut into nine 2 m sections so ground bounces spread out.
    Json sections = Json::object();
    for (int i = 1; i <= 9; ++i) sections["F" + std::to_string(i)] = Json{{"layer", 1}, {"cracks", 0}};
    fight["arena"] = Json{{"name", "Open floor (no positions)"}, {"strata", Json::array({Json{{"layer", 1}, {"crackLimit", 3}}, Json{{"layer", 2}, {"crackLimit", 3}}})},
                          {"sections", sections}, {"walls", Json::object()}};
    fight["rounds"] = Json::array({Json{{"name", "Round 1"}, {"steps", Json::array()}}});

    const ub::Loaded l = ub::resolveFight(fight, fights);
    ub::OrderedMap<ub::Profile> profiles;
    for (std::size_t i = 0; i < ids.size(); ++i) {
      const std::string kit = matchup[i].substr(0, matchup[i].find(':'));
      profiles.set(ids[i], ub::parseProfile(readJson(root / "fixtures" / "profiles" / (kit + ".json"))));
    }
    ub::PlayOptions opts;
    opts.seed = std::stoull(arg(args, "--seed", "1"));
    opts.roundFrames = std::stoll(arg(args, "--frames", std::to_string(l.rules.roundFrames.value_or(3600))));
    const ub::PlayResult r = ub::play(l.fight, l.rules, l.kits, profiles, opts);

    Json steps = Json::array();
    for (const auto& s : r.steps) steps.push_back(ub::stepToJson(s));
    if (const std::string out = arg(args, "--emit"); !out.empty()) {
      Json emitted = fight;
      emitted["id"] = "play-seed-" + std::to_string(opts.seed);
      emitted["source"] = Json{{"generator", "fight-play"}, {"seed", opts.seed}, {"winner", r.winner}, {"how", r.how}};
      emitted["rounds"][0]["steps"] = steps;
      std::ofstream(out) << emitted.dump(2) << "\n";
    }
    if (has("--json")) {
      Json o = Json::object();
      o["seed"] = opts.seed;
      o["winner"] = r.winner;
      o["how"] = r.how;
      o["frames"] = r.frames;
      o["steps"] = r.steps.size();
      o["illegal"] = r.illegal;
      Json prov = Json::object();
      for (const auto& [k, n] : r.provisional) prov[k] = n;
      o["provisionalDefaults"] = prov;
      o["report"] = ub::reportToJson(r.report);
      std::cout << o.dump(2) << "\n";
    } else {
      std::cout << ub::formatReport(r.report, !has("--no-ledger"));
      std::cout << "\nRESULT " << (r.winner.empty() ? std::string("no winner") : r.winner + " wins") << " (" << r.how << ") after " << r.frames
                << "f, " << r.steps.size() << " steps, seed " << opts.seed << "\n";
      if (!r.provisional.empty()) {
        std::cout << "PROVISIONAL AI DEFAULTS USED\n";
        for (const auto& [k, n] : r.provisional) std::cout << "  " << n << "× " << k << "\n";
      }
    }
    return r.illegal > 0 || r.how == "stalled" ? 1 : 0;
  } catch (const std::exception& e) {
    std::cerr << "fight-play: " << e.what() << "\n";
    return 2;
  }
}
