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

TEST_CASE("Phase 4: damage by move adds up to the damage dealt, and no move lands more often than it's used") {
  const Matchup m = zeusBia();
  const BatchResult r = run(m, 1, 60);
  for (const auto& [id, t] : r.fighters) {
    INFO(id);
    Int sum = 0;
    for (const auto& [k, d] : t.damageBy) {
      INFO(k);
      sum += d.damage;
      CHECK(d.hits > 0);
      CHECK(d.damage >= d.hits);
      if (const Int* uses = t.inputs.find(k)) CHECK(d.hits <= *uses);
    }
    CHECK(sum == t.damageDealt);
    CHECK(!t.damageBy.empty());
  }
}

TEST_CASE("Phase 4 sweeps: --set to a value already there changes nothing; a real change moves the result") {
  const BatchResult base = run(zeusBia(), 1, 40);
  const auto same = [&](const std::vector<std::string>& sets) {
    std::vector<Override> o;
    for (const auto& s : sets) o.push_back(parseOverride(s));
    const BatchResult r = run(loadMatchup(UNBOUNDED_ROOT, {"zeus:1", "bia:2"}, o), 1, 40);
    return r.framesSum == base.framesSum && r.stepsSum == base.stepsSum && r.fighters.find("zeus")->wins == base.fighters.find("zeus")->wins;
  };
  // Profile, kit (both spellings) and rules, each set to what the files already say.
  const std::string blocked = std::to_string(zeusBia().loaded.rules.exhaustion.blocked);
  CHECK(same({"bia.profile.neutral.walk=22", "bia.movement.ratings.backDash=1", "zeus.kit.id=\"zeus\"", "rules.exhaustion.blocked=" + blocked}));
  CHECK_FALSE(same({"bia.profile.neutral.sidestep=40"}));
  CHECK_FALSE(same({"bia.movement.ratings.range=10"}));
}

TEST_CASE("Phase 4 sweeps: bad paths are refused with the reason") {
  const auto refused = [](const std::string& s, const std::string& why) {
    try {
      loadMatchup(UNBOUNDED_ROOT, {"zeus:1", "bia:2"}, {parseOverride(s)});
    } catch (const std::exception& e) {
      INFO(e.what());
      return std::string(e.what()).find(why) != std::string::npos;
    }
    return false;
  };
  CHECK(refused("bia.profile.nope.x=1", "there's no \"nope\" there"));
  CHECK(refused("kronus.profile.x=1", "start with a fighter"));
  CHECK(refused("bia.stance.x=1", "profile, kit or movement"));
  CHECK_THROWS(parseOverride("no-equals-sign"));
  CHECK(parseOverride("a.b=30").value == Json(30));
  CHECK(parseOverride("a.b=walk in").value == Json("walk in"));
}
