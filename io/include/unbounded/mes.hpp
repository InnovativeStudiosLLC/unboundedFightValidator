#pragma once
// MES (Move Effectiveness Score): the Move List Creation Guide's Step 4 formulas, computed from a
// kit. A design-time score, never read by the engine or the AI, so it may use floating point. That's
// why it lives here and not in the core.

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include "unbounded/io.hpp"

namespace ub {

// fixtures/rules/mes.json: the guide's coefficients, plus the values it leaves open (provisional).
struct MesRules {
  double startup = 0, active = 0, recovery = 0, range = 0, propulsion = 0, damage = 0, guard = 0, mechanic = 0;
  double taxPerCategory = 0, counterHitSkill = 0, outlierStdDevs = 0;
  OrderedMap<double> propulsionBy, pip, effects;
};
MesRules parseMesRules(const Json& j);
MesRules loadMesRules(const std::filesystem::path& root);

struct MesScore {
  std::string input, name, kind;
  bool airborne = false;       // needs to be in the air (tells Zeus's two `3`s apart)
  Int tier = 0;
  double startup = 0, active = 0, recovery = 0, range = 0, propulsion = 0, damage = 0, guard = 0, mechanic = 0, conditional = 0, effects = 0;
  int categories = 0;          // how many of the above scored (the tax counts these)
  double total = 0;            // after the complexity tax
  bool inAverage = false;      // strikes and throws; a parry's worth is what it catches, which MES can't see
  std::string outlier;         // "high", "low" or empty, against this kit's own spread
  std::vector<std::string> missing;  // kit values the formulas wanted and didn't get (scored 0 or defaulted)
};

struct MesReport {
  std::string character;
  Int tier = 0;
  std::vector<MesScore> moves;         // kit order
  std::vector<std::string> unscored;   // stances, movement, respawns: no formula fits
  Int averaged = 0;
  double average = 0, spread = 0, sum = 0;  // over the moves in the average; spread = standard deviation
};

// Every move the kit has at `tier`, scored.
MesReport scoreKit(const Kit& kit, Int tier, const Rules& rules, const MesRules& mes);

// Markdown, ready for a character's 📊 MES Evaluation page. `rosterAverage` adds the deviation line.
std::string formatMes(const MesReport& r, std::optional<double> rosterAverage = std::nullopt);
Json mesToJson(const MesReport& r);

}  // namespace ub
