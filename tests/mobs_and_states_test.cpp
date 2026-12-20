// Port of legacy-ts/test/mobs-and-states.test.ts (13 tests).
#include "helpers.hpp"

using namespace ub;
using namespace ub::test;
using V = std::vector<std::string>;

namespace {

Json base() { return j(R"({ "health": 100, "guard": 100, "exhaustion": 0 })"); }

Json zeusAt(Int tier, const Json& res = Json::object()) {
  Json start = base();
  start["resources"] = res;
  return Json{{"id", "zeus"}, {"kit", zeus()}, {"tier", tier}, {"start", start}};
}
Json wraiths(Int n = 3) {
  return Json{{"id", "W"}, {"kit", kit("wraith")}, {"tier", 2}, {"count", n}, {"group", "Wraiths"}, {"start", base()}};
}
Json kronus(const Json& res = Json::object()) {
  Json start = base();
  start["resources"] = res;
  return Json{{"id", "kronus"}, {"kit", kit("kronus")}, {"tier", 10}, {"start", start}};
}
Json pair(Json a, Json b) { return Json::array({std::move(a), std::move(b)}); }

}  // namespace

TEST_CASE("mob: wraiths target Zeus by default; Zeus must name a target") {
  const Report r = runWith(pair(zeusAt(1), wraiths()), j(R"([
    { "n": 1, "actor": "W1", "input": "1", "outcome": "hit", "claims": { "zeus": { "health": 96 } } },
    { "n": 2, "actor": "zeus", "input": "1", "outcome": "hit" }
  ])"));
  REQUIRE(codesAt(r) == V{"2:REQUIREMENT_UNMET"});
  CHECK(contains(r.errors[0].message, "needs a \"target\""));
}

TEST_CASE("mob: two normals disperse a wraith; hitting it again is flagged once") {
  const Report r = runWith(pair(zeusAt(1), wraiths()), j(R"([
    { "n": 1, "actor": "zeus", "input": "1", "target": "W1", "outcome": "hit" },
    { "n": 2, "actor": "zeus", "input": "1", "target": "W1", "outcome": "hit", "claims": { "W1": { "state": "dispersed" } } },
    { "n": 3, "actor": "zeus", "input": "1", "target": "W1", "outcome": "hit" },
    { "n": 4, "actor": "zeus", "input": "1", "target": "W1", "outcome": "hit" }
  ])"));
  CHECK(codesAt(r) == V{"3:REQUIREMENT_UNMET"});
}

TEST_CASE("empty slot: expected-empty input passes, a real move fails") {
  CHECK(runWith(pair(zeusAt(3), wraiths(1)), j(R"([{ "n": 1, "actor": "zeus", "input": "f+3", "expect": "empty" }])")).errors.empty());
  const Report r = runWith(pair(zeusAt(3), wraiths(1)), j(R"([{ "n": 1, "actor": "zeus", "input": "1", "expect": "empty" }])"));
  REQUIRE(!r.errors.empty());
  CHECK(r.errors[0].code == IssueCode::REQUIREMENT_UNMET);
}

TEST_CASE("tier-up: a resource threshold unlocks the next tier mid-fight") {
  Json z = zeusAt(3, j(R"({ "airConversions": 99 })"));
  z["resources"] = j(R"({ "airConversions": { "start": 0, "events": { "convert:launch": 1 } } })");
  z["tierUp"] = j(R"({ "resource": "airConversions", "at": 100, "tier": 4 })");
  const Report r = runWith(pair(z, wraiths(1)), j(R"([
    { "n": 1, "actor": "zeus", "input": "2", "target": "W1", "outcome": "hit" },
    { "n": 2, "actor": "zeus", "input": "1", "target": "W1", "outcome": "hit", "conversion": true, "claims": { "zeus": { "tier": 4, "airConversions": 100 } } }
  ])"));
  CHECK(r.errors.empty());
}

TEST_CASE("Stormform: entry needs 30 Storm Charge; R1→ moves cost 25 and it ends below 25") {
  const Report low = runWith(pair(zeusAt(4, j(R"({ "stormCharge": 20 })")), wraiths(1)), j(R"([{ "n": 1, "actor": "zeus", "input": "R1+3" }])"));
  REQUIRE(!low.errors.empty());
  CHECK(contains(low.errors[0].message, "needs stormCharge ≥ 30 (has 20)"));
  const Report r = runWith(pair(zeusAt(4, j(R"({ "stormCharge": 30 })")), wraiths(3)), j(R"([
    { "n": 1, "actor": "zeus", "input": "R1+3", "claims": { "zeus": { "inState": "stormform" } } },
    { "n": 2, "actor": "zeus", "input": "R1" },
    { "n": 3, "actor": "zeus", "input": "R1→d+2", "targets": ["W1", "W2"], "extraTargets": 1, "outcome": "hit", "claims": { "zeus": { "stormCharge": 5 } } }
  ])"));
  CHECK(r.errors.empty());
  CHECK(r.final.find("zeus")->inStates.empty());  // Stormform ended
}

TEST_CASE("area hits need an area-of-effect state") {
  const Report r = runWith(pair(zeusAt(4), wraiths(2)), j(R"([
    { "n": 1, "actor": "zeus", "input": "R1" },
    { "n": 2, "actor": "zeus", "input": "R1→d+2", "targets": ["W1", "W2"], "outcome": "hit" }
  ])"));
  REQUIRE(!r.errors.empty());
  CHECK(contains(r.errors[0].message, "isn't in an area-of-effect state"));
}

TEST_CASE("Χρόνος: grabs stack it on the opponent; each stack adds 1f startup, doubled in Seal") {
  const Report r = runWith(pair(zeusAt(3), kronus(j(R"({ "gauge": 50 })"))), j(R"([
    { "n": 1, "actor": "kronus", "input": "1+2", "outcome": "hit", "claims": { "zeus": { "chronos": 1 } } },
    { "n": 2, "actor": "zeus", "input": "rise, 1", "startup": 10, "outcome": "block" },
    { "n": 3, "actor": "kronus", "input": "R1", "claims": { "kronus": { "inState": "seal" } } },
    { "n": 4, "actor": "zeus", "input": "1", "startup": 10, "outcome": "block" }
  ])"));
  REQUIRE(codesAt(r) == V{"4:FRAME_MISMATCH"});
  CHECK(contains(r.errors[0].message, "computed 11f (9 base +2f 1 Χρόνος)"));
}

TEST_CASE("Δεσμός chain: follow-ups need the opener and spend gauge; only the opener adds Χρόνος") {
  const Report bad = runWith(pair(zeusAt(3), kronus(j(R"({ "gauge": 50 })"))), j(R"([{ "n": 1, "actor": "kronus", "input": "3→f+3", "outcome": "hit" }])"));
  REQUIRE(!bad.errors.empty());
  CHECK(contains(bad.errors[0].message, "only after 3 hits"));
  const Report r = runWith(pair(zeusAt(3), kronus(j(R"({ "gauge": 0 })"))), j(R"([
    { "n": 1, "actor": "kronus", "input": "3", "outcome": "hit", "claims": { "kronus": { "gauge": 25 }, "zeus": { "chronos": 1 } } },
    { "n": 2, "actor": "kronus", "input": "3→d+3", "outcome": "hit", "claims": { "kronus": { "gauge": 3 }, "zeus": { "chronos": 1 } } }
  ])"));
  CHECK(r.errors.empty());
}

TEST_CASE("Καταπίνω needs 50 gauge and consumes all of it") {
  const Report low = runWith(pair(zeusAt(3), kronus(j(R"({ "gauge": 49 })"))), j(R"([{ "n": 1, "actor": "kronus", "input": "R1+3", "outcome": "hit" }])"));
  REQUIRE(!low.errors.empty());
  CHECK(contains(low.errors[0].message, "needs gauge ≥ 50"));
  // 40 + 1.5 × 60 = 130 damage
  const Report r = runWith(pair(zeusAt(3), kronus(j(R"({ "gauge": 60 })"))),
                           j(R"([{ "n": 1, "actor": "kronus", "input": "R1+3", "outcome": "hit", "claims": { "kronus": { "gauge": 0 }, "zeus": { "health": 0 } } }])"));
  CHECK(r.errors.empty());
}

TEST_CASE("Ἅρπαγος only connects on an airborne target") {
  const Report r = runWith(pair(zeusAt(3), kronus(j(R"({ "gauge": 30 })"))), j(R"([{ "n": 1, "actor": "kronus", "input": "R1+1+2", "outcome": "hit" }])"));
  REQUIRE(!r.errors.empty());
  CHECK(contains(r.errors[0].message, "only connects against an airborne target"));
}

TEST_CASE("a crater makes the lips named for that layer") {
  const Report r = runWith(pair(zeusAt(1), kronus()), j(R"([
    { "n": 1, "actor": "kronus", "input": "d+2", "outcome": "hit", "env": { "section": "S" }, "arena": { "S": { "state": "crater", "layer": 2 }, "lip 2": { "state": "intact" } } }
  ])"), j(R"({ "strata": [{ "layer": 1, "crackLimit": 1 }, { "layer": 2, "crackLimit": 2 }], "sections": { "S": { "layer": 1, "cracks": 0, "lip": { "2": ["lip 2"] } } }, "walls": {} })"));
  CHECK(r.errors.empty());
}

TEST_CASE("Zeus vs. Wraiths passes: opening hits retargeted, #15 is a Rebound (fixed 2026-12-19)") {
  const Report r = runFixture("zeus-vs-wraiths");
  CHECK(r.errors.empty());
  const Snapshot& z = *r.final.find("zeus");
  CHECK(z.tier == 4);
  CHECK(z.health == 3);
  CHECK(*z.resources.find("stormCharge") == 20);
  // multiple attackers resolve independently: no "1v1 only" open rule
  CHECK(std::none_of(r.warnings.begin(), r.warnings.end(), [](const Issue& w) { return contains(w.message, "All frame data is 1v1"); }));
  CHECK(r.warnings.size() == 1);  // only the untimed rest/regen note is left
}

TEST_CASE("Stormform: the enhanced R1→d+2 disperses a wraith in one hit; the enhanced R1→2 only launches") {
  const Json st = j(R"({ "stormCharge": 60 })");
  auto zeusWith = [&] { Json z = Json{{"id", "zeus"}, {"kit", zeus()}, {"tier", 4}, {"start", base()}}; z["start"]["resources"] = st; return z; };
  const Report slam = runWith(pair(zeusWith(), wraiths(2)), j(R"([
    { "n": 1, "actor": "zeus", "input": "R1+3" },
    { "n": 2, "actor": "zeus", "input": "R1" },
    { "n": 3, "actor": "zeus", "input": "R1→d+2", "targets": ["W1", "W2"], "outcome": "hit", "claims": { "W1": { "state": "dispersed" }, "W2": { "state": "dispersed" } } }
  ])"));
  CHECK(slam.errors.empty());
  const Report launch = runWith(pair(zeusWith(), wraiths(1)), j(R"([
    { "n": 1, "actor": "zeus", "input": "R1+3" },
    { "n": 2, "actor": "zeus", "input": "R1" },
    { "n": 3, "actor": "zeus", "input": "R1→2", "target": "W1", "outcome": "hit", "claims": { "W1": { "state": "launch" } } }
  ])"));
  CHECK(launch.errors.empty());
}

TEST_CASE("Zeus vs. Kronus: the choreography passes on the clock; respawns are full resets and gauge carries") {
  const Report r = runFixture("zeus-vs-kronus", RunOptions{true, true});
  CHECK(r.errors.empty());
  // Round 2 opens with Kronus rebuilt: full health, gauge kept from Round 1.
  const auto& r2 = r.rounds.at(1).rows.at(0);
  CHECK(r2.fighters.find("kronus")->health == 100);
  CHECK(*r2.fighters.find("kronus")->resources.find("gauge") == 90);
  // Zeus never takes his winner's recovery, so he goes into Round 3 at 39.
  CHECK(r.rounds.at(2).rows.at(0).fighters.find("zeus")->health == 39);
  // Καταπίνω empties the gauge; Zeus's own damage in Round 5 buys the 20-gauge Seal back.
  CHECK(*r.rounds.at(3).rows.back().fighters.find("kronus")->resources.find("gauge") == 0);
}

TEST_CASE("Crown fight: passes as approved; a parried attack costs 4%; on the clock Leonidas still Collapses") {
  const Report r = runFixture("zeus-vs-leonidas");
  CHECK(r.errors.empty());
  // Ἀσπίς catches Zeus's jab: a parried attack pays the blocked-attack cost.
  CHECK(r.rounds.at(0).rows.at(6).fighters.find("zeus")->exhaustion == 4);
  // Neutral-only rest and regen: the Collapse finish survives the clock.
  const Report c = runFixture("zeus-vs-leonidas", RunOptions{false, true});
  const auto& l = *c.rounds.at(2).rows.at(34).fighters.find("leonidas");
  CHECK(l.exhaustion == 100);
}

TEST_CASE("Zeus vs. Zelus: Μίμησις stores a whiff-punished move, plays it back 2f slower; the slot survives death") {
  const Report r = runFixture("zeus-vs-zelus");
  CHECK(r.errors.empty());
  // #17: the gold u+2 crumples and deals Zeus's 13; #18 converts 14 × 2.25 = 31.5, rounded down.
  CHECK(r.rounds.at(0).rows.at(16).fighters.find("zeus")->health == 67);
  CHECK(r.rounds.at(0).rows.at(17).fighters.find("zeus")->health == 36);
  CHECK(r.final.find("zeus")->tier == 1);
}
