// MES: the Move List Creation Guide's formulas, checked by hand against real and altered kits.
#include <cmath>

#include "helpers.hpp"
#include "unbounded/mes.hpp"

using namespace ub;
using namespace ub::test;

namespace {
MesReport score(const Json& k, Int tier) {
  return scoreKit(parseKit(k), tier, parseRules(rules()), parseMesRules(fixture("fixtures/rules/mes.json")));
}
MesScore move(const MesReport& r, const std::string& input) {
  for (const auto& s : r.moves) if (s.input == input) return s;
  throw std::runtime_error("no " + input);
}
Json withMove(Json k, const std::string& input, const std::string& key, const Json& value) {
  for (auto& m : k["moves"]) if (m["input"] == input) m[key] = value;
  return k;
}
}  // namespace

TEST_CASE("MES scores Zeus's jab by the formulas") {
  const MesReport r = score(zeus(), 0);
  const MesScore s = move(r, "1");  // 9f, −2/+5, 2f active and 16f recovery by default, 5 damage, 4 guard
  CHECK(s.startup == Approx(2.25 * 21));
  CHECK(s.active == Approx(5 * std::log(3.0)));
  CHECK(s.recovery == Approx(0.13 * 24));
  CHECK(s.block == Approx(-0.28));
  CHECK(s.hit == Approx(0.35));
  CHECK(s.damage == Approx(6 * std::sqrt(5.0)));
  CHECK(s.guard == Approx(2.0));
  CHECK(s.total == Approx(s.startup + s.active + s.recovery + s.block + s.hit + s.range + s.propulsion + s.damage + s.guard));
  CHECK(s.missing == std::vector<std::string>{"recovery"});
}

TEST_CASE("MES moves with the kit") {
  const double base = move(score(zeus(), 0), "2").total;
  CHECK(move(score(withMove(zeus(), "2", "startup", 12), 0), "2").total == Approx(base + 4 * 2.25));
  CHECK(move(score(withMove(zeus(), "2", "damage", 20), 0), "2").total > base);
  CHECK(move(score(withMove(zeus(), "2", "whiffRecovery", 40), 0), "2").total < base);
  CHECK(move(score(withMove(zeus(), "2", "onBlock", 5), 0), "2").total == Approx(base + 16 * 0.14));
  CHECK(move(score(withMove(zeus(), "f+1", "onHit", 8), 0), "f+1").total > move(score(zeus(), 0), "f+1").total);
}

TEST_CASE("A complex kit is allowed a higher average") {
  const MesRules mes = parseMesRules(fixture("fixtures/rules/mes.json"));
  for (const char* k : {"aspasia", "bia", "hermes", "kronus", "leonidas", "momus", "penia", "ponos", "zelus", "zeus"})
    CHECK(score(kit(k), 2).allowance == 0);  // simple since strings went (Jacob, 2026-12-28)
  CHECK(score(kit("kronus"), 2).systems.size() == 3);
  CHECK(score(kit("zelus"), 0).systems.empty());

  Json k = zeus();  // Sky Step, plus four declared systems, one of them out of tier
  k["systems"] = j(R"([{"name": "a", "tier": 1}, {"name": "b", "tier": 1}, {"name": "c"}, {"name": "d", "tier": 2}])");
  const MesReport t1 = score(k, 1), t2 = score(k, 2);
  CHECK(t1.systems.size() == 4);
  CHECK(t1.allowance == Approx(2.0));
  CHECK(t2.allowance == Approx(4.0));
  CHECK(judge(t1, t1.average - 6, mes).verdict == "in band");     // 6 over: past ±5, inside +2
  CHECK(judge(score(zeus(), 1), score(zeus(), 1).average - 6, mes).verdict == "above band");
  CHECK(judge(t1, t1.average + 6, mes).verdict == "below band");  // the allowance only raises the ceiling
}

TEST_CASE("MES respects tier, and leaves parries and stances out of the average") {
  const MesReport t0 = score(zeus(), 0), t1 = score(zeus(), 1);
  CHECK_THROWS(move(t0, "R1→2"));
  CHECK_NOTHROW(move(t1, "R1→2"));
  CHECK_FALSE(move(t0, "b+1").inAverage);
  CHECK(move(t0, "b+1").range == 0);
  CHECK(t0.averaged == 12);
  CHECK(std::find(t1.unscored.begin(), t1.unscored.end(), "R1") != t1.unscored.end());
}

TEST_CASE("MES names the kit values it had to do without") {
  const auto missing = move(score(zeus(), 0), "f+1").missing;
  CHECK(std::find(missing.begin(), missing.end(), "guard damage") != missing.end());
  const auto thr = move(score(zeus(), 0), "1+2").missing;
  CHECK(std::find(thr.begin(), thr.end(), "guard damage") == thr.end());  // throws can't be blocked
}

TEST_CASE("MES scores counter-hit states, mechanics and conditions") {
  CHECK(move(score(bia(), 0), "d+2").conditional > 0);          // hard KD, launch on counter-hit
  CHECK(move(score(bia(), 0), "1").mechanic == Approx(2.0));     // one Momentum
  CHECK(move(score(kit("kronus"), 0), "2").mechanic == Approx(2 * 8.0 / 5));
  CHECK(move(score(kit("aspasia"), 0), "f+1").effects == Approx(3.0));  // Numb
  CHECK(move(score(kit("kronus"), 2), "3→3").effects == 0);      // a Δεσμός follow-up isn't a grab: no Χρόνος
}

TEST_CASE("Every kit scores at every tier") {
  for (const char* k : {"aspasia", "bia", "demeter", "hermes", "kronus", "leonidas", "momus", "penia", "ponos", "wraith", "zelus", "zeus"})
    for (Int t = 0; t <= 10; ++t) {
      const MesReport r = score(kit(k), t);
      CHECK(r.averaged > 0);
      CHECK(std::isfinite(r.average));
      CHECK_FALSE(formatMes(r).empty());
    }
}

TEST_CASE("Demeter is the complex kit, and her replaced throw isn't scored") {
  const Json k = kit("demeter");
  CHECK(score(k, 0).allowance == 0);
  CHECK(score(k, 2).systems.size() == 4);
  CHECK(score(k, 6).systems.size() == 7);  // six declared, plus Wither
  CHECK(score(k, 6).allowance == Approx(8.0));
  auto count = [&](Int tier, const std::string& name) {
    Int n = 0;
    for (const auto& s : score(k, tier).moves) if (s.name == name) ++n;
    return n;
  };
  CHECK(count(1, "Root Bind (Spring)") == 1);
  CHECK(count(2, "Root Bind (Spring)") == 0);  // Ῥίζωσις replaces it
}
