// Port of legacy-ts/test/real-fight.test.ts (4 tests).
#include "helpers.hpp"

using namespace ub;
using namespace ub::test;

TEST_CASE("Zeus vs. Bia: every health, guard, Exhaustion, Momentum and arena claim matches") {
  const Report report = runFixture("zeus-vs-bia");
  CHECK(report.errors.empty());
}

TEST_CASE("Zeus vs. Bia passes: Winded/Spent +2f recovery shifts block and hit advantage (decided 2026-12-19)") {
  CHECK(parseRules(rules()).recoveryPenaltyAffectsAdvantage);
  CHECK(runFixture("zeus-vs-bia").pass);
}

TEST_CASE("Zeus vs. Bia: end state matches the handoff") {
  const Report report = runFixture("zeus-vs-bia");
  const Snapshot& z = *report.final.find("zeus");
  const Snapshot& b = *report.final.find("bia");
  CHECK(z.health == 8);
  CHECK(z.guard == 46);
  CHECK(z.exhaustion == 0);
  CHECK(b.health == 14);
  CHECK(b.exhaustion == 95);
  CHECK(*b.resources.find("momentum") == 1);
  CHECK(std::find(b.conditions.begin(), b.conditions.end(), "Spent") != b.conditions.end());
  CHECK(b.layer == 0);  // she never reached Layer 1
  CHECK(report.arena.sections.find("A")->state == std::optional<std::string>("crater"));
  CHECK(report.arena.walls.find("A-lip")->state == "marked");
}

TEST_CASE("ledgers print round by round") {
  const Report report = runFixture("zeus-vs-bia");
  const std::string text = formatReport(report);
  REQUIRE(report.rounds.size() == 3);
  const char* names[] = {"Contact", "The Floor", "The Pit"};
  for (int i = 0; i < 3; ++i) CHECK(contains(text, "Round " + std::to_string(i + 1) + " · " + names[i]));
  std::size_t ends = 0;
  for (std::size_t p = text.find("end of round:"); p != std::string::npos; p = text.find("end of round:", p + 1)) ++ends;
  CHECK(ends == 3);
  std::size_t rows = 0;
  for (const auto& r : report.rounds) rows += r.rows.size();
  CHECK(rows == 37);  // one ledger row per step
  CHECK(contains(text, "\n  23  Bia   1 "));  // #23 has its own ledger row
}
