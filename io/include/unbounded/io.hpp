#pragma once
// The JSON boundary: fight/kit/rules files in, reports out. This is the only code that touches
// nlohmann/json or the filesystem. The core library never sees JSON.

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include "unbounded/ai.hpp"
#include "unbounded/space.hpp"
#include "unbounded/types.hpp"

namespace ub {

// ordered_json keeps object keys in file order (plain nlohmann::json sorts them), which reports need.
using Json = nlohmann::ordered_json;

struct Loaded {
  Fight fight;
  Rules rules;
  OrderedMap<Kit> kits;  // keyed by fighter-entry id
};

// Loads a fight file plus the kits and rules it points at (paths relative to the fight file).
// Throws std::runtime_error on bad input.
Loaded loadFight(const std::filesystem::path& fightPath, const std::optional<std::string>& rulesOverride = std::nullopt);
Loaded resolveFight(const Json& fight, const std::filesystem::path& base, const std::optional<std::string>& rulesOverride = std::nullopt);

Kit parseKit(const Json& j);
Rules parseRules(const Json& j);
Map parseMap(const Json& j);
Profile parseProfile(const Json& j);  // Phase 3: fixtures/profiles/<id>.json
Json stepToJson(const Step& s);       // the inputs of a step (what the AI writes)
Map loadMap(const std::filesystem::path& p);

// Phase 3/4: an AI matchup ("zeus:1", "bia:2") as a fight file on an open floor, fighters
// rules.match.startDistance apart. Mirror matches get "2" on the second id. `root` is the repo.
struct Matchup {
  Json fight;                   // the fight file (fight-play --emit writes it with the AI's steps)
  std::vector<std::string> ids; // fighter ids, in order
  Loaded loaded;
  OrderedMap<Profile> profiles; // fixtures/profiles/<kit>.json (or archetypes/<a>.json for kit:tier@a), keyed by fighter id
};
// Phase 4: one value changed before the matchup loads. `path` is dotted: "<fighter>.profile.<key…>"
// (the AI profile), "<fighter>.kit.<key…>" (that fighter's kit; "kit" may be left out only for
// "movement…"), or "rules.<key…>". Keys must exist up to the last one, which may be new.
struct Override {
  std::string path;
  Json value;
};
// "bia.profile.neutral.walk=30" → {path, 30}. The value is JSON if it parses (30, true, [1,2]), else a string.
Override parseOverride(const std::string& text);
// An entry may end in @archetype ("zeus:1@grappler") to play that kit with an archetype profile.
Matchup loadMatchup(const std::filesystem::path& root, const std::vector<std::string>& entries, const std::vector<Override>& overrides = {});

// Same shape and key order as the TypeScript `JSON.stringify(report, null, 2)`.
Json reportToJson(const Report& r);
std::string reportJsonText(const Report& r);

// The plain-text report (CLI default) and the Markdown report (--md).
std::string formatReport(const Report& r, bool ledger = true);
std::string formatMarkdown(const Report& r, const Fight& fight, const std::string& checkedOn);

}  // namespace ub
