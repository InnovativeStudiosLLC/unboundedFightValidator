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
