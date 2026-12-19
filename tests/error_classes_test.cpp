// Port of legacy-ts/test/error-classes.test.ts (17 tests).
#include "helpers.hpp"

using namespace ub;
using namespace ub::test;
using V = std::vector<std::string>;

// ---------- the four classes from the handoff ----------

TEST_CASE("unknown move: Zeus's f+3 is empty until Tier 7") {
  const Report r = run(j(R"([{ "n": 1, "actor": "zeus", "input": "f+3", "outcome": "hit" }])"));
  const auto c = codes(r);
  REQUIRE(std::find(c.begin(), c.end(), "UNKNOWN_MOVE") != c.end());
  const Issue& e = *std::find_if(r.errors.begin(), r.errors.end(), [](const Issue& x) { return x.code == IssueCode::UNKNOWN_MOVE; });
  CHECK(stepText(*e.step) == "1");
  CHECK(e.round == 1);
  CHECK(contains(e.message, "no move \"f+3\""));
}

TEST_CASE("unknown move: Bia has nothing on b+1 by design") {
  const Report r = run(j(R"([{ "n": 1, "actor": "bia", "input": "b+1" }])"));
  CHECK(codes(r) == V{"UNKNOWN_MOVE"});
}

TEST_CASE("resource below cost: a move that costs more than the fighter has") {
  Json kit = zeus();
  kit["resources"] = j(R"({ "stormCharge": { "min": 0, "max": 3, "start": 0 } })");
  kit["moves"].push_back(j(R"J({ "input": "R1+3", "name": "Καταιγίδα (test cost)", "tier": 1, "kind": "state", "startup": null, "cost": { "stormCharge": 3 } })J"));
  MiniOpts shortOpts;
  shortOpts.zeusKit = kit;
  shortOpts.startZeus = j(R"({ "resources": { "stormCharge": 1 } })");
  const Report shortR = run(j(R"([{ "n": 1, "actor": "zeus", "input": "R1+3" }])"), shortOpts);
  const auto c = codes(shortR);
  REQUIRE(std::find(c.begin(), c.end(), "RESOURCE_BELOW_COST") != c.end());
  const Issue& e = *std::find_if(shortR.errors.begin(), shortR.errors.end(), [](const Issue& x) { return x.code == IssueCode::RESOURCE_BELOW_COST; });
  CHECK(contains(e.message, "costs 3 stormCharge; Zeus has 1"));

  MiniOpts enoughOpts;
  enoughOpts.zeusKit = kit;
  enoughOpts.startZeus = j(R"({ "resources": { "stormCharge": 3 } })");
  const Report enough = run(j(R"([{ "n": 1, "actor": "zeus", "input": "R1+3", "claims": { "zeus": { "stormCharge": 0 } } }])"), enoughOpts);
  const auto c2 = codes(enough);
  CHECK(std::find(c2.begin(), c2.end(), "RESOURCE_BELOW_COST") == c2.end());
  CHECK(std::find(c2.begin(), c2.end(), "LEDGER_MISMATCH") == c2.end());  // cost is deducted
}

TEST_CASE("requirement unmet: tier — Sky Step at Tier 0") {
  MiniOpts o;
  o.zeusTier = 0;
  const Report r = run(j(R"([{ "n": 1, "actor": "zeus", "input": "R1" }])"), o);
  REQUIRE(codes(r) == V{"REQUIREMENT_UNMET"});
  CHECK(contains(r.errors[0].message, "unlocks at Tier 1; Zeus is Tier 0"));
}

TEST_CASE("requirement unmet: Rebound without a landed R1→f+2") {
  const Report blocked = run(j(R"([
    { "n": 1, "actor": "zeus", "input": "R1" },
    { "n": 2, "actor": "zeus", "input": "R1→f+2", "outcome": "block" },
    { "n": 3, "actor": "zeus", "input": "Rebound" }
  ])"));
  const auto c = codes(blocked);
  CHECK(std::find(c.begin(), c.end(), "REQUIREMENT_UNMET") != c.end());
  REQUIRE(firstAt(blocked, "3"));
  CHECK(contains(firstAt(blocked, "3")->message, "only after R1→f+2 hits"));

  const Report landed = run(j(R"([
    { "n": 1, "actor": "zeus", "input": "R1" },
    { "n": 2, "actor": "zeus", "input": "R1→f+2", "outcome": "hit", "env": { "section": "A" } },
    { "n": 3, "actor": "zeus", "input": "Rebound" },
    { "n": 4, "actor": "zeus", "input": "R1", "note": "Rebound resets the Sky Step limit" }
  ])"));
  CHECK(codes(landed).empty());
}

TEST_CASE("requirement unmet: a second Sky Step before touching ground") {
  const Report r = run(j(R"([{ "n": 1, "actor": "zeus", "input": "R1" }, { "n": 2, "actor": "zeus", "input": "R1" }])"));
  REQUIRE(codes(r) == V{"REQUIREMENT_UNMET"});
  CHECK(contains(r.errors[0].message, "one Sky Step per airborne sequence"));
}

TEST_CASE("requirement unmet: air move from the ground") {
  const Report r = run(j(R"([{ "n": 1, "actor": "zeus", "input": "R1→2", "outcome": "hit" }])"));
  const auto c = codes(r);
  CHECK(std::find(c.begin(), c.end(), "REQUIREMENT_UNMET") != c.end());
  CHECK(contains(r.errors[0].message, "must be airborne"));
}

TEST_CASE("requirement unmet: Perfect Guard doesn't work on throws") {
  const Report r = run(j(R"([{ "n": 1, "actor": "bia", "input": "1+2", "outcome": "perfect-guard" }])"));
  REQUIRE(codes(r) == V{"REQUIREMENT_UNMET"});
  CHECK(contains(r.errors[0].message, "throws can't be blocked or Perfect Guarded"));
}

TEST_CASE("requirement unmet: claimed conversion on a non-convertible state (stagger)") {
  MiniOpts o;
  o.startZeus = j(R"({ "guard": 10 })");
  const Report r = run(j(R"([
    { "n": 1, "actor": "bia", "input": "f+3", "outcome": "block" },
    { "n": 2, "actor": "bia", "input": "u+1", "outcome": "hit", "conversion": true }
  ])"), o);
  const auto c = codes(r);
  CHECK(std::find(c.begin(), c.end(), "REQUIREMENT_UNMET") != c.end());
  REQUIRE(firstAt(r, "2"));
  CHECK(contains(firstAt(r, "2")->message, "stagger is not convertible"));
}

TEST_CASE("arena contradiction: wall splat into a wall that doesn't exist yet") {
  const Report r = run(j(R"([{ "n": 1, "actor": "bia", "input": "1+2", "outcome": "hit", "env": { "wall": "A-lip" } }])"));
  REQUIRE(codes(r) == V{"ARENA_CONTRADICTION"});
  CHECK(contains(r.errors[0].message, "Wall \"A-lip\" doesn't exist"));
}

TEST_CASE("arena contradiction: ground bounce on a section that isn't in the arena") {
  const Report r = run(j(R"([{ "n": 1, "actor": "bia", "input": "u+2", "outcome": "hit", "env": { "section": "B" } }])"));
  CHECK(codes(r) == V{"ARENA_CONTRADICTION"});
}

TEST_CASE("arena contradiction: claimed arena state disagrees with the computed one") {
  const Report r = run(j(R"([{ "n": 1, "actor": "bia", "input": "u+2", "outcome": "hit", "env": { "section": "A" }, "arena": { "A": { "state": "crater" } } }])"));
  REQUIRE(codes(r) == V{"ARENA_CONTRADICTION"});
  CHECK(contains(r.errors[0].message, "A.state: claimed crater, computed intact"));
}

TEST_CASE("arena: a used wall breaks on the second splat, then contradicts on the third") {
  MiniOpts o;
  o.arena = j(R"({ "walls": { "W": { "state": "intact" } } })");
  const Report r = run(j(R"([
    { "n": 1, "actor": "bia", "input": "1+2", "outcome": "hit", "env": { "wall": "W" } },
    { "n": 2, "actor": "bia", "input": "1+2", "outcome": "hit", "env": { "wall": "W" } },
    { "n": 3, "actor": "bia", "input": "1+2", "outcome": "hit", "env": { "wall": "W" } }
  ])"), o);
  CHECK(contains(r.rounds[0].rows[1].result, "wallBreak"));
  REQUIRE(codes(r) == V{"ARENA_CONTRADICTION"});
  CHECK(stepText(*r.errors[0].step) == "3");
}

// ---------- the extra classes ----------

TEST_CASE("frame mismatch: Spent adds +2f startup") {
  MiniOpts o;
  o.startBia = j(R"({ "exhaustion": 80 })");
  const Report r = run(j(R"([{ "n": 1, "actor": "bia", "input": "f+1", "startup": 12, "outcome": "block" }])"), o);
  REQUIRE(codes(r) == V{"FRAME_MISMATCH"});
  CHECK(contains(r.errors[0].message, "claimed 12f startup, computed 14f"));
}

TEST_CASE("ledger mismatch: wrong health and Momentum claims") {
  const Report r = run(j(R"([{ "n": 1, "actor": "bia", "input": "f+1", "outcome": "hit", "claims": { "zeus": { "health": 90 }, "bia": { "momentum": 0 } } }])"));
  CHECK(codes(r) == V{"LEDGER_MISMATCH", "LEDGER_MISMATCH"});
}

TEST_CASE("window miss: a guaranteed follow-up that doesn't fit the stagger") {
  MiniOpts o;
  o.startZeus = j(R"({ "guard": 10 })");
  o.startBia = j(R"({ "exhaustion": 80 })");
  const Report r = run(j(R"([
    { "n": 1, "actor": "bia", "input": "f+3", "outcome": "block" },
    { "n": 2, "actor": "bia", "input": "2", "outcome": "hit" }
  ])"), o);
  const auto c = codes(r);
  CHECK(std::find(c.begin(), c.end(), "WINDOW_MISS") != c.end());  // Spent 2 is 22f, stagger is ~20f
}

TEST_CASE("interrupt timing is checked") {
  const Report ok = run(j(R"([
    { "n": 1, "actor": "bia", "input": "1+2" },
    { "n": 2, "actor": "zeus", "input": "1", "outcome": "hit", "interrupts": true }
  ])"));
  CHECK(codes(ok).empty());
  const Report late = run(j(R"([
    { "n": 1, "actor": "bia", "input": "1" },
    { "n": 2, "actor": "zeus", "input": "d+2", "outcome": "hit", "interrupts": true }
  ])"));
  CHECK(codes(late) == V{"REQUIREMENT_UNMET"});
}
