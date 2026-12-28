// MES scoring. See mes.hpp; the coefficients and their sources are in fixtures/rules/mes.json.
#include "unbounded/mes.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <stdexcept>

#include "unbounded/validator.hpp"

namespace ub {

namespace {

double num(Int v) { return static_cast<double>(v); }
double num(Fixed f) { return static_cast<double>(f.raw) / static_cast<double>(Fixed::kScale); }

std::string dp1(double v) {
  char b[32];
  std::snprintf(b, sizeof b, "%.1f", v);
  return b;
}
double round2(double v) { return std::round(v * 100) / 100; }

double lookup(const OrderedMap<double>& m, const std::string& key, double fallback) {
  const double* v = m.find(key);
  return v ? *v : fallback;
}
double effect(const MesRules& r, const std::string& key) {
  const double* v = r.effects.find(key);
  if (!v) throw std::runtime_error("mes.json: effects has no \"" + key + "\".");
  return *v;
}

OrderedMap<double> numbers(const Json& j) {
  OrderedMap<double> out;
  for (auto it = j.begin(); it != j.end(); ++it) if (it.value().is_number()) out.set(it.key(), it.value().get<double>());
  return out;
}

}  // namespace

MesRules parseMesRules(const Json& j) {
  MesRules r;
  const Json& f = j.at("formula");
  r.startup = f.at("startup").get<double>();
  r.active = f.at("active").get<double>();
  r.recovery = f.at("recovery").get<double>();
  r.range = f.at("range").get<double>();
  r.propulsion = f.at("propulsion").get<double>();
  r.damage = f.at("damage").get<double>();
  r.guard = f.at("guard").get<double>();
  r.mechanic = f.at("mechanic").get<double>();
  r.taxPerCategory = j.at("complexityTax").at("perCategory").get<double>();
  r.counterHitSkill = j.at("counterHitSkill").at("value").get<double>();
  r.outlierStdDevs = j.at("outlierStdDevs").get<double>();
  r.propulsionBy = numbers(j.at("propulsion"));
  r.pip = numbers(j.at("mechanicPip"));
  r.effects = numbers(j.at("effects"));
  return r;
}

MesRules loadMesRules(const std::filesystem::path& root) {
  const auto p = root / "fixtures" / "rules" / "mes.json";
  std::ifstream in(p, std::ios::binary);
  if (!in) throw std::runtime_error("Can't read " + p.string());
  return parseMesRules(Json::parse(in));
}

MesReport scoreKit(const Kit& kit, Int tier, const Rules& rules, const MesRules& mes) {
  MesReport out;
  out.character = kit.character;
  out.tier = tier;
  const MovementProfile body = movementAtTier(kit, rules.movementBaseline, tier);
  const double width = num(rules.movementBaseline.mmPerWidth);
  if (width <= 0) throw std::runtime_error("MES needs space.mmPerWidth in the rules.");

  for (const Move& m : kit.moves) {
    if (m.tier > tier) continue;
    if (m.kind != "strike" && m.kind != "throw" && m.kind != "parry") {
      out.unscored.push_back(m.input);
      continue;
    }
    MesScore s;
    s.input = m.input;
    s.name = m.name.value_or("");
    s.kind = m.kind;
    s.tier = m.tier;
    s.inAverage = m.kind != "parry";
    for (const auto& q : m.requirements) if (q.type == Requirement::Type::Airborne) s.airborne = true;

    // Frames.
    std::optional<Int> startup;
    if (m.startup.kind == Startup::Kind::Number) startup = m.startup.value;
    else if (m.startup.kind == Startup::Kind::Split) startup = m.startup.ground ? m.startup.ground : m.startup.air;
    if (startup) s.startup = mes.startup / num(std::max<Int>(*startup, 1));
    else s.missing.push_back("startup");
    const Int activeFrames = m.kind == "parry" ? m.catchWindow.value_or(rules.parryCatchWindow.value_or(0)) : rules.clock.activeFrames;
    s.active = mes.active * std::log(1 + num(activeFrames));
    // Whiff recovery first, as the clock does; an air move that lands recovers for its landing frames.
    std::optional<Int> recovery = m.whiffRecovery ? m.whiffRecovery : m.recovery ? m.recovery : m.landing;
    if (!recovery) {
      if (const Int* d = rules.clock.recovery.find(m.kind)) recovery = *d;
      s.missing.push_back("recovery");
    }
    if (recovery) s.recovery = mes.recovery / num(std::max<Int>(*recovery, 1));

    // Range and propulsion, in widths. A parry catches whatever reaches it, so it has no range of its own.
    if (m.kind != "parry") s.range = mes.range * std::log(1 + num(moveReach(m, m.input, body)) / width);
    auto propulsion = [&](const std::optional<std::string>& state) {
      double p = m.kind == "parry" ? 0 : num(body.pushback) / width;
      if (state) {
        const double* v = mes.propulsionBy.find(*state);
        if (!v) throw std::runtime_error("mes.json: propulsion has no \"" + *state + "\" (" + kit.id + " " + m.input + ").");
        p = *v;
      }
      if (m.carry) p += num(*m.carry);
      return mes.propulsion * std::log(1 + p);
    };
    s.propulsion = propulsion(m.hitState);

    // Payoff.
    if (m.damage) s.damage = mes.damage * std::sqrt(num(std::max<Int>(*m.damage, 0)));
    else if (m.kind != "parry") s.missing.push_back("damage");
    if (m.guardDamage) s.guard = mes.guard * num(*m.guardDamage);
    else if (m.kind == "strike") s.missing.push_back("guard damage");  // throws and parries aren't blocked
    double pips = 0;
    if (m.onHitGain) {
      for (const auto& [res, n] : *m.onHitGain) pips += num(n) / lookup(mes.pip, res, 1);
    } else if (m.kind == "strike") {
      for (const auto& [res, def] : kit.resources)
        if (const Int* n = def.events.find("hit"); n && def.minTier.value_or(0) <= tier) pips += num(*n) / lookup(mes.pip, res, 1);
    }
    s.mechanic = mes.mechanic * pips;

    // Conditional and effects.
    if (m.counterHitState) s.conditional = std::max(0.0, propulsion(m.counterHitState) - s.propulsion) * mes.counterHitSkill;
    if (m.armour) s.effects += effect(mes, "armour");
    if (m.evasive) s.effects += effect(mes, "evasive");
    if (m.wall) s.effects += effect(mes, "wall");
    if (m.hitState == std::optional<std::string>("crumple")) s.effects += effect(mes, "crumple");
    if (m.hitState == std::optional<std::string>("stagger")) s.effects += effect(mes, "stagger");
    if (m.drain) s.effects += effect(mes, "drain");
    if (m.appliesOnHit) s.effects += effect(mes, "condition");
    for (const auto& inf : kit.inflicts) {
      const bool grabs = m.grab.value_or(m.kind == "throw");
      const bool named = inf.inputs.empty() || std::find(inf.inputs.begin(), inf.inputs.end(), m.input) != inf.inputs.end();
      if (m.kind != "parry" && (inf.on == "grab" ? grabs : named)) s.effects += effect(mes, "condition");
    }

    double sum = 0;
    for (const double v : {s.startup, s.active, s.recovery, s.range, s.propulsion, s.damage, s.guard, s.mechanic, s.conditional, s.effects}) {
      sum += v;
      if (v > 0) ++s.categories;
    }
    s.total = sum / (1 + mes.taxPerCategory * std::max(0, s.categories - 1));
    out.moves.push_back(std::move(s));
  }

  for (const auto& s : out.moves) if (s.inAverage) { ++out.averaged; out.sum += s.total; }
  if (out.averaged > 0) {
    out.average = out.sum / num(out.averaged);
    double sq = 0;
    for (const auto& s : out.moves) if (s.inAverage) sq += (s.total - out.average) * (s.total - out.average);
    out.spread = std::sqrt(sq / num(out.averaged));
    for (auto& s : out.moves)
      if (s.inAverage && out.spread > 1e-9 && std::abs(s.total - out.average) >= mes.outlierStdDevs * out.spread)
        s.outlier = s.total > out.average ? "high" : "low";
  }
  return out;
}

std::string formatMes(const MesReport& r, std::optional<double> rosterAverage) {
  std::vector<const MesScore*> rows;
  for (const auto& s : r.moves) rows.push_back(&s);
  std::stable_sort(rows.begin(), rows.end(), [](const MesScore* a, const MesScore* b) { return a->total > b->total; });

  std::string o = "## " + r.character + ", Tier " + std::to_string(r.tier) + "\n\n";
  o += "| Move | Kind | MES | Frames | Range | Push | Dmg | Guard | Mech | CH | Effects | Notes |\n";
  o += "| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |\n";
  for (const MesScore* s : rows) {
    std::string notes = s->outlier.empty() ? "" : s->outlier + " outlier";
    auto add = [&](const std::string& t) { notes += (notes.empty() ? "" : "; ") + t; };
    if (!s->inAverage) add("not in the average");
    // Default recovery is the norm on today's grids, so it's counted below the table instead of on every row.
    std::string gaps;
    for (const auto& g : s->missing) if (g != "recovery") gaps += (gaps.empty() ? "" : ", ") + g;
    if (!gaps.empty()) add("no " + gaps + " in the kit");
    o += "| " + s->input + (s->airborne && s->input.find("air") == std::string::npos && s->input.find("R1") == std::string::npos ? " (airborne)" : "") +
         (s->name.empty() ? "" : " " + s->name) + " | " + s->kind + " | **" + dp1(s->total) + "** | " + dp1(s->startup + s->active + s->recovery) + " | " +
         dp1(s->range) + " | " + dp1(s->propulsion) + " | " + dp1(s->damage) + " | " + dp1(s->guard) + " | " + dp1(s->mechanic) + " | " + dp1(s->conditional) +
         " | " + dp1(s->effects) + " | " + notes + " |\n";
  }
  o += "\nAverage **" + dp1(r.average) + "** over " + std::to_string(r.averaged) + " strikes and throws, spread " + dp1(r.spread) + ", sum " + dp1(r.sum) + ".";
  if (rosterAverage) {
    const double d = r.average - *rosterAverage;
    o += " Against the average of the kits listed (" + dp1(*rosterAverage) + "): " + (d >= 0 ? "+" : "") + dp1(d) + ".";
  }
  o += "\n";
  const auto defaults = std::count_if(r.moves.begin(), r.moves.end(), [](const MesScore& s) {
    return std::find(s.missing.begin(), s.missing.end(), "recovery") != s.missing.end();
  });
  if (defaults > 0) o += "Default recovery used on " + std::to_string(defaults) + " of " + std::to_string(r.moves.size()) + " moves.\n";
  if (!r.unscored.empty()) {
    o += "Not scored:";
    for (std::size_t i = 0; i < r.unscored.size(); ++i) o += (i ? ", " : " ") + r.unscored[i];
    o += ".\n";
  }
  return o;
}

Json mesToJson(const MesReport& r) {
  Json moves = Json::array();
  for (const auto& s : r.moves) {
    Json parts = Json{{"startup", round2(s.startup)}, {"active", round2(s.active)}, {"recovery", round2(s.recovery)}, {"range", round2(s.range)},
                      {"propulsion", round2(s.propulsion)}, {"damage", round2(s.damage)}, {"guard", round2(s.guard)}, {"mechanic", round2(s.mechanic)},
                      {"conditional", round2(s.conditional)}, {"effects", round2(s.effects)}};
    moves.push_back(Json{{"input", s.input}, {"name", s.name}, {"kind", s.kind}, {"tier", s.tier}, {"airborne", s.airborne}, {"mes", round2(s.total)},
                         {"inAverage", s.inAverage}, {"categories", s.categories}, {"parts", parts}, {"outlier", s.outlier}, {"missing", s.missing}});
  }
  return Json{{"character", r.character}, {"tier", r.tier}, {"average", round2(r.average)}, {"spread", round2(r.spread)}, {"sum", round2(r.sum)},
              {"averaged", r.averaged}, {"moves", moves}, {"unscored", r.unscored}};
}

}  // namespace ub
