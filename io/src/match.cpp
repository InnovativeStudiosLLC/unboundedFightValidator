// Phase 3/4: build an AI matchup's fight file (shared by fight-play and fight-batch).
#include <algorithm>
#include <fstream>
#include <sstream>
#include <stdexcept>

#include "unbounded/io.hpp"

namespace ub {

namespace {

Json readJson(const std::filesystem::path& p) {
  std::ifstream in(p, std::ios::binary);
  if (!in) throw std::runtime_error("Can't read " + p.string());
  std::stringstream ss;
  ss << in.rdbuf();
  return Json::parse(ss.str());
}

}  // namespace

Matchup loadMatchup(const std::filesystem::path& root, const std::vector<std::string>& entries) {
  if (entries.size() != 2) throw std::runtime_error("A matchup is two fighters, like zeus:1 bia:2.");
  const std::filesystem::path fights = root / "fixtures" / "fights";
  Matchup m;
  Json& fight = m.fight;
  fight = Json::object();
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
  std::vector<std::string> kits, profileFiles;
  for (const auto& e0 : entries) {
    // kit:tier, or kit:tier@archetype to play the kit with fixtures/profiles/archetypes/<archetype>.json.
    std::string e = e0;
    const auto at = e.find('@');
    if (at != std::string::npos) {
      const std::string a = e.substr(at + 1);
      if (a.empty() || a.find('/') != std::string::npos || a.find('.') != std::string::npos)
        throw std::runtime_error("An archetype after @ is a file name in fixtures/profiles/archetypes, got \"" + a + "\".");
      profileFiles.push_back("archetypes/" + a + ".json");
      e = e.substr(0, at);
    } else {
      profileFiles.push_back("");
    }
    const auto colon = e.find(':');
    if (colon == std::string::npos) throw std::runtime_error("Matchup entries look like zeus:1, got \"" + e + "\".");
    const std::string kit = e.substr(0, colon);
    std::string id = kit;
    if (std::find(m.ids.begin(), m.ids.end(), id) != m.ids.end()) id += "2";  // mirror matches
    m.ids.push_back(id);
    kits.push_back(kit);
    fight["fighters"].push_back(Json{{"id", id}, {"kit", "../kits/" + kit + ".json"}, {"tier", std::stoll(e.substr(colon + 1))},
                                     {"start", Json{{"health", 100}, {"guard", 100}, {"exhaustion", 0}}}});
  }
  fight["title"] = m.ids[0] + " vs. " + m.ids[1] + " (AI)";
  // No positions yet: a plain floor, cut into nine 2 m sections so ground bounces spread out.
  Json sections = Json::object();
  for (int i = 1; i <= 9; ++i) sections["F" + std::to_string(i)] = Json{{"layer", 1}, {"cracks", 0}};
  fight["arena"] = Json{{"name", "Open floor (no positions)"}, {"strata", Json::array({Json{{"layer", 1}, {"crackLimit", 3}}, Json{{"layer", 2}, {"crackLimit", 3}}})},
                        {"sections", sections}, {"walls", Json::object()}};
  fight["rounds"] = Json::array({Json{{"name", "Round 1"}, {"steps", Json::array()}}});

  m.loaded = resolveFight(fight, fights);
  for (std::size_t i = 0; i < m.ids.size(); ++i)
    m.profiles.set(m.ids[i], parseProfile(readJson(root / "fixtures" / "profiles" / (profileFiles[i].empty() ? kits[i] + ".json" : profileFiles[i]))));
  return m;
}

}  // namespace ub
