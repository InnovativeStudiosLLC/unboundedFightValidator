#pragma once
// The JSON boundary: fight/kit/rules files in, reports out. This is the only code that touches
// nlohmann/json or the filesystem. The core library never sees JSON.

#include <filesystem>
#include <optional>
#include <string>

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

// Same shape and key order as the TypeScript `JSON.stringify(report, null, 2)`.
Json reportToJson(const Report& r);
std::string reportJsonText(const Report& r);

// The plain-text report (CLI default) and the Markdown report (--md).
std::string formatReport(const Report& r, bool ledger = true);
std::string formatMarkdown(const Report& r, const Fight& fight, const std::string& checkedOn);

}  // namespace ub
