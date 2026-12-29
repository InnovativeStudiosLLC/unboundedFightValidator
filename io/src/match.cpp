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

std::vector<std::string> splitDots(const std::string& s) {
  std::vector<std::string> out;
  std::size_t at = 0;
  while (true) {
    const std::size_t dot = s.find('.', at);
    out.push_back(s.substr(at, dot == std::string::npos ? std::string::npos : dot - at));
    if (dot == std::string::npos) break;
    at = dot + 1;
  }
  return out;
}

// Sets doc[keys[from]]…[keys.back()] = value. Every key but the last must exist.
void setPath(Json& doc, const std::vector<std::string>& keys, std::size_t from, const Json& value, const std::string& whole) {
  if (from >= keys.size()) throw std::runtime_error("--set " + whole + ": the path names no key.");
  Json* at = &doc;
  for (std::size_t i = from; i < keys.size(); ++i) {
    const std::string& k = keys[i];
    const bool last = i + 1 == keys.size();
    if (at->is_array()) {
      const bool digits = !k.empty() && std::all_of(k.begin(), k.end(), [](char c) { return c >= '0' && c <= '9'; });
      if (!digits || std::stoul(k) >= at->size()) throw std::runtime_error("--set " + whole + ": \"" + k + "\" isn't an index of that list.");
      at = &(*at)[std::stoul(k)];
    } else if (at->is_object()) {
      if (!last && !at->contains(k)) throw std::runtime_error("--set " + whole + ": there's no \"" + k + "\" there.");
      at = &(*at)[k];
    } else {
      throw std::runtime_error("--set " + whole + ": \"" + keys[i - 1] + "\" isn't an object or a list.");
    }
  }
  *at = value;
}

}  // namespace

Override parseOverride(const std::string& text) {
  const auto eq = text.find('=');
  if (eq == std::string::npos || eq == 0) throw std::runtime_error("--set and --sweep look like bia.profile.neutral.walk=30, got \"" + text + "\".");
  Override o;
  o.path = text.substr(0, eq);
  const std::string v = text.substr(eq + 1);
  try {
    o.value = Json::parse(v);
  } catch (const std::exception&) {
    o.value = v;
  }
  return o;
}

Matchup loadMatchup(const std::filesystem::path& root, const std::vector<std::string>& entries, const std::vector<Override>& overrides) {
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
    if (rules.contains("match") && rules["match"].contains("arenaLength")) fight["arenaLength"] = rules["match"]["arenaLength"];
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

  std::vector<Json> profiles;
  for (std::size_t i = 0; i < kits.size(); ++i)
    profiles.push_back(readJson(root / "fixtures" / "profiles" / (profileFiles[i].empty() ? kits[i] + ".json" : profileFiles[i])));
  for (const auto& o : overrides) {
    const std::vector<std::string> keys = splitDots(o.path);
    if (keys[0] == "rules") {
      if (fight["rules"].is_string()) fight["rules"] = readJson(fights / fight["rules"].get<std::string>());
      setPath(fight["rules"], keys, 1, o.value, o.path);
      continue;
    }
    const auto it = std::find(m.ids.begin(), m.ids.end(), keys[0]);
    if (it == m.ids.end() || keys.size() < 2)
      throw std::runtime_error("--set " + o.path + ": start with a fighter (" + m.ids[0] + ", " + m.ids[1] + ") or \"rules\".");
    const auto i = static_cast<std::size_t>(it - m.ids.begin());
    if (keys[1] == "profile") {
      setPath(profiles[i], keys, 2, o.value, o.path);
    } else {
      Json& kit = fight["fighters"][i]["kit"];
      if (kit.is_string()) kit = readJson(fights / kit.get<std::string>());
      if (keys[1] == "kit") setPath(kit, keys, 2, o.value, o.path);
      else if (keys[1] == "movement") setPath(kit, keys, 1, o.value, o.path);
      else throw std::runtime_error("--set " + o.path + ": after the fighter comes profile, kit or movement.");
    }
  }

  m.loaded = resolveFight(fight, fights);
  for (std::size_t i = 0; i < m.ids.size(); ++i) m.profiles.set(m.ids[i], parseProfile(profiles[i]));
  return m;
}

}  // namespace ub
