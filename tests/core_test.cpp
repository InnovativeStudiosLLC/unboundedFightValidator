// C++-only tests: fixed-point arithmetic, determinism, and the 2026-12-19 recovery-penalty decision.
#include "helpers.hpp"

using namespace ub;
using namespace ub::test;

TEST_CASE("fixed point: rounding matches JS Math.round (half toward +infinity)") {
  CHECK(roundHalfUp(45, 10) == 5);    // 4.5 → 5
  CHECK(roundHalfUp(44, 10) == 4);
  CHECK(roundHalfUp(-45, 10) == -4);  // Math.round(-4.5) === -4
  CHECK(roundHalfUp(-46, 10) == -5);
  CHECK(roundHalfUp(0, 10) == 0);
}

TEST_CASE("fixed point: prints like a JS number") {
  CHECK(formatFixed(Fixed{22500}) == "2.25");
  CHECK(formatFixed(Fixed{20000}) == "2");
  CHECK(formatFixed(Fixed{800}) == "0.08");
  CHECK(formatFixed(Fixed{15000}) == "1.5");
  CHECK(formatFixed(Fixed{-15000}) == "-1.5");
}

TEST_CASE("fixed point: conversion and layer damage") {
  // Zeus's u+2 crumple into 2: 12 × 2.25 = 27 (Zeus vs. Bia #9).
  const Report r = run(j(R"([
    { "n": 1, "actor": "zeus", "input": "u+2", "outcome": "hit" },
    { "n": 2, "actor": "zeus", "input": "2", "outcome": "hit", "conversion": true, "claims": { "bia": { "health": 60 } } }
  ])"));
  CHECK(r.errors.empty());
}

TEST_CASE("loader rejects fractions where the core needs an integer") {
  MiniOpts o;
  o.startZeus = j(R"({ "health": 99.5 })");
  CHECK_THROWS_WITH(run(j(R"([])"), o), Catch::Contains("must be a whole number"));
}

TEST_CASE("determinism: the same fight gives byte-identical reports") {
  const std::string a = reportJsonText(runFixture("zeus-vs-wraiths"));
  const std::string b = reportJsonText(runFixture("zeus-vs-wraiths"));
  CHECK(a == b);
}

TEST_CASE("decision 2026-12-19: with the penalty off, the corrected Bia claims fail at exactly #23, #25, #30, #31") {
  const Loaded l = loadFight(std::string(UNBOUNDED_ROOT) + "/fixtures/fights/zeus-vs-bia.json");
  Rules off = l.rules;
  off.recoveryPenaltyAffectsAdvantage = false;
  const Report r = validateFight(l.fight, off, l.kits);
  std::vector<std::string> got;
  for (const auto& e : r.errors) got.push_back(stepText(*e.step) + ":" + issueCodeName(e.code));
  CHECK(got == std::vector<std::string>{"23:ADVANTAGE_MISMATCH", "25:ADVANTAGE_MISMATCH", "30:ADVANTAGE_MISMATCH", "31:ADVANTAGE_MISMATCH"});
}

TEST_CASE("rules 2026-12-19: recovery between rounds is capped at 50") {
  const Json steps = j(R"([{ "n": 1, "actor": "zeus", "input": "1", "outcome": "hit" }])");
  auto withRecovery = [&](int health) {
    Json fight = Json::object();
    fight["id"] = "t"; fight["title"] = "t"; fight["status"] = "test";
    fight["rules"] = rules();
    fight["fighters"] = Json::array({Json{{"id", "zeus"}, {"kit", zeus()}, {"tier", 1}, {"start", j(R"({ "health": 40, "guard": 100, "exhaustion": 0 })")}},
                                     Json{{"id", "bia"}, {"kit", bia()}, {"tier", 2}, {"start", j(R"({ "health": 100, "guard": 100, "exhaustion": 0 })")}}});
    fight["arena"] = j(R"({ "strata": [{ "layer": 1, "crackLimit": 3 }], "sections": {}, "walls": {} })");
    Json r2 = Json{{"name", "R2"}, {"steps", steps}};
    r2["sets"] = Json{{"zeus", Json{{"health", health}}}};
    fight["rounds"] = Json::array({Json{{"name", "R1"}, {"steps", steps}}, r2});
    const Loaded l = resolveFight(fight, UNBOUNDED_ROOT);
    return validateFight(l.fight, l.rules, l.kits);
  };
  CHECK(withRecovery(90).errors.empty());                 // 40 → 90: +50, at the cap
  REQUIRE(codes(withRecovery(91)) == std::vector<std::string>{"REQUIREMENT_UNMET"});
  CHECK(contains(withRecovery(91).errors[0].message, "recovers 51 health between rounds (40 → 91); the cap is 50"));
  // a skill-based recovery inside the cap is an input, not an open rule
  const Report ok = withRecovery(90);
  CHECK(std::none_of(ok.warnings.begin(), ok.warnings.end(), [](const Issue& w) { return contains(w.message, "starts the round with"); }));
}

TEST_CASE("rules 2026-12-19: Rebound leaves Zeus at +20 and has frame values now") {
  const Report r = run(j(R"([
    { "n": 1, "actor": "zeus", "input": "R1" },
    { "n": 2, "actor": "zeus", "input": "R1→f+2", "outcome": "hit", "env": { "section": "A" } },
    { "n": 3, "actor": "zeus", "input": "Rebound", "claims": {} },
    { "n": 4, "actor": "zeus", "input": "R1", "at": 20 }
  ])"));
  CHECK(r.errors.empty());
  CHECK(std::none_of(r.warnings.begin(), r.warnings.end(), [](const Issue& w) { return contains(w.message, "Rebound has no frame values"); }));
}

TEST_CASE("rules 2026-12-19 (provisional): damage through armour is 50%") {
  // Bia's 2 has armour on frames 5-14; Zeus's 1 (5 damage) absorbed → 2 (2.5 rounds down, 2026-12-19)
  const Report r = run(j(R"([{ "n": 1, "actor": "zeus", "input": "1", "outcome": "absorbed", "claims": { "bia": { "health": 98 } } }])"));
  CHECK(r.errors.empty());
}

TEST_CASE("rules 2026-12-19: an interrupted attack costs no Exhaustion, and that's no longer an open rule") {
  const Report r = run(j(R"([
    { "n": 1, "actor": "bia", "input": "1+2" },
    { "n": 2, "actor": "zeus", "input": "1", "outcome": "hit", "interrupts": true, "claims": { "bia": { "exhaustion": 0 } } }
  ])"));
  CHECK(r.errors.empty());
  CHECK(std::none_of(r.warnings.begin(), r.warnings.end(), [](const Issue& w) { return contains(w.message, "interrupted is undefined"); }));
}

TEST_CASE("estimate 2026-12-19: Kronus gains 1 gauge per 3 health lost, remainder carried") {
  Json k = Json{{"id", "kronus"}, {"kit", kit("kronus")}, {"tier", 10}, {"start", j(R"({ "health": 100, "guard": 100, "exhaustion": 0 })")}};
  Json z = Json{{"id", "zeus"}, {"kit", zeus()}, {"tier", 1}, {"start", j(R"({ "health": 100, "guard": 100, "exhaustion": 0 })")}};
  // Zeus's 2 does 12: +4 gauge. A jab does 5: 5 more lost → 17 total → 5 gauge (remainder 2).
  const Report r = runWith(Json::array({z, k}), j(R"([
    { "n": 1, "actor": "zeus", "input": "2", "outcome": "hit", "env": { "terminal": "softKD" }, "claims": { "kronus": { "gauge": 4 } } },
    { "n": 2, "actor": "kronus", "input": "rise" },
    { "n": 3, "actor": "zeus", "input": "1", "outcome": "hit", "claims": { "kronus": { "gauge": 5 } } }
  ])"));
  CHECK(r.errors.empty());
}
