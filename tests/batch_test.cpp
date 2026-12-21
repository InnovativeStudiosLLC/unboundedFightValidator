// Phase 4: batch balance runs.
#include "helpers.hpp"

#include "unbounded/ai.hpp"
#include "unbounded/batch.hpp"

using namespace ub;
using namespace ub::test;

namespace {

Matchup zeusBia() { return loadMatchup(UNBOUNDED_ROOT, {"zeus:1", "bia:2"}); }

BatchResult run(const Matchup& m, std::uint64_t first, Int count) {
  BatchOptions o;
  o.firstSeed = first;
  o.count = count;
  return runBatch(m.loaded.fight, m.loaded.rules, m.loaded.kits, m.profiles, o);
}

}  // namespace

TEST_CASE("Phase 4: with the ledger off, a fight ends exactly as it does with the ledger on") {
  const Matchup m = zeusBia();
  for (std::uint64_t seed = 1; seed <= 15; ++seed) {
    INFO("seed " << seed);
    PlayOptions on, off;
    on.seed = off.seed = seed;
    off.ledger = false;
    const PlayResult a = play(m.loaded.fight, m.loaded.rules, m.loaded.kits, m.profiles, on);
    const PlayResult b = play(m.loaded.fight, m.loaded.rules, m.loaded.kits, m.profiles, off);
    CHECK(a.winner == b.winner);
    CHECK(a.how == b.how);
    CHECK(a.frames == b.frames);
    CHECK(a.steps.size() == b.steps.size());
    CHECK(a.report.errors.size() == b.report.errors.size());
    CHECK(a.report.final.find("zeus")->health == b.report.final.find("zeus")->health);
    CHECK(a.report.final.find("bia")->health == b.report.final.find("bia")->health);
    REQUIRE(b.report.rounds.size() == 1);
    CHECK(b.report.rounds[0].rows.size() <= 1);
    CHECK(a.report.rounds[0].rows.size() > 1);
  }
}

TEST_CASE("Phase 4: a split seed range merged in order equals one run over the whole range") {
  const Matchup m = zeusBia();
  const BatchResult whole = run(m, 1, 30);
  BatchResult parts;
  merge(parts, run(m, 1, 7));
  merge(parts, run(m, 8, 13));
  merge(parts, run(m, 21, 10));
  CHECK(parts.fights == whole.fights);
  CHECK(parts.framesSum == whole.framesSum);
  CHECK(parts.framesMin == whole.framesMin);
  CHECK(parts.framesMax == whole.framesMax);
  CHECK(parts.stepsSum == whole.stepsSum);
  for (const auto& [id, t] : whole.fighters) {
    const FighterTally* p = parts.fighters.find(id);
    REQUIRE(p);
    CHECK(p->wins == t.wins);
    CHECK(p->damageDealt == t.damageDealt);
    CHECK(p->healthLeftOnWin == t.healthLeftOnWin);
    std::vector<std::pair<std::string, Int>> a(t.inputs.begin(), t.inputs.end()), b(p->inputs.begin(), p->inputs.end());
    CHECK(a == b);  // key order included
  }
}

TEST_CASE("Phase 4: the tallies add up, and they agree with playing the seeds one by one") {
  const Matchup m = zeusBia();
  const BatchResult r = run(m, 100, 20);
  CHECK(r.fights == 20);
  Int wins = 0;
  for (const auto& [id, t] : r.fighters) {
    wins += t.wins;
    CHECK(t.wins == t.koWins + t.timeoutWins);
  }
  CHECK(wins + r.draws + r.stalled == r.fights);
  CHECK(r.illegalFights == 0);
  Int zeusWins = 0, frames = 0;
  for (std::uint64_t seed = 100; seed < 120; ++seed) {
    PlayOptions o;
    o.seed = seed;
    const PlayResult p = play(m.loaded.fight, m.loaded.rules, m.loaded.kits, m.profiles, o);
    if (p.winner == "zeus") ++zeusWins;
    frames += p.frames;
  }
  CHECK(r.fighters.find("zeus")->wins == zeusWins);
  CHECK(r.framesSum == frames);
}
