// Demeter: seasons, seeds, Pinned and Wither (2026-12-28).
#include "helpers.hpp"

using namespace ub;
using namespace ub::test;

namespace {
Json fighter(const char* id, Int tier) {
  return Json{{"id", id}, {"kit", kit(id)}, {"tier", tier}, {"start", j(R"({ "health": 100, "guard": 100, "exhaustion": 0 })")}};
}
Report run(Int tier, const char* steps) { return runWith(Json::array({fighter("demeter", tier), fighter("zeus", 1)}), j(steps)); }
}  // namespace

TEST_CASE("Seasons: a turn costs 10 guard, and Summer joins at Tier 5") {
  const char* turns = R"([{ "n": 1, "actor": "demeter", "input": "R1" }, { "n": 2, "actor": "demeter", "input": "R1" }, { "n": 3, "actor": "demeter", "input": "R1" }])";
  const Report six = run(6, turns);
  CHECK(six.errors.empty());
  CHECK(six.final.find("demeter")->guard == 70);
  CHECK(six.final.find("demeter")->inStates == std::vector<std::string>{"winter"});
  CHECK(run(4, R"([{ "n": 1, "actor": "demeter", "input": "R1" }, { "n": 2, "actor": "demeter", "input": "R1" }])").final.find("demeter")->inStates == std::vector<std::string>{"winter"});  // no Summer before Tier 5
}

TEST_CASE("Seeds: dormant in Spring, live after the turn, and stepping off in time is safe") {
  const Report r = run(6, R"([
    { "n": 1, "actor": "demeter", "input": "R1" },
    { "n": 2, "actor": "demeter", "input": "3" },
    { "n": 3, "actor": "zeus", "input": "sidestep" },
    { "n": 4, "actor": "demeter", "input": "R1" },
    { "n": 5, "actor": "zeus", "input": "sidestep" }
  ])");
  CHECK(r.errors.empty());
  CHECK(r.rounds[0].rows[2].fighters.find("zeus")->health == 100);
  CHECK(r.final.find("zeus")->health == 100);  // the 20f fuse: his sidestep is clear in 15f
}

TEST_CASE("Seeds: below Tier 3 a turn out of Spring bursts them, and the harvest adds 10 for each") {
  const Report low = run(2, R"([{ "n": 1, "actor": "demeter", "input": "R1" }, { "n": 2, "actor": "demeter", "input": "3" }, { "n": 3, "actor": "demeter", "input": "R1" }])");
  CHECK(low.final.find("zeus")->health == 88);  // Winter thorns: 12
  const Report r = run(6, R"([{ "n": 1, "actor": "demeter", "input": "R1" }, { "n": 2, "actor": "demeter", "input": "3" }, { "n": 3, "actor": "demeter", "input": "3" },
    { "n": 4, "actor": "demeter", "input": "R1+3", "outcome": "hit" }])");
  CHECK(r.errors.empty());
  CHECK(r.final.find("zeus")->health == 45);  // 35 + 20
}

TEST_CASE("Ῥίζωσις: pins, and the seed is thorns if the season turns") {
  const Report r = run(6, R"([{ "n": 1, "actor": "demeter", "input": "R1" }, { "n": 2, "actor": "demeter", "input": "1+2", "outcome": "hit" }, { "n": 3, "actor": "zeus", "input": "rise" }])");
  CHECK(r.errors.size() == 1);  // Pinned
  const Report t = run(6, R"([{ "n": 1, "actor": "demeter", "input": "R1" }, { "n": 2, "actor": "demeter", "input": "1+2", "outcome": "hit" }, { "n": 3, "actor": "demeter", "input": "R1" }, { "n": 4, "actor": "zeus", "input": "rise" }])");
  CHECK(t.errors.empty());
  CHECK(t.final.find("zeus")->health == 82);
}

TEST_CASE("Harvest Claim: its body seed survives a turn, so Θέρος can burst it as Summer thorns") {
  const Report r = run(6, R"x([{ "n": 1, "actor": "demeter", "input": "R1" }, { "n": 2, "actor": "demeter", "input": "1+2 (behind)", "fromBehind": true, "outcome": "hit" },
    { "n": 3, "actor": "demeter", "input": "R1" }, { "n": 4, "actor": "zeus", "input": "rise" }, { "n": 5, "actor": "demeter", "input": "3", "outcome": "hit" }])x");
  CHECK(r.errors.empty());
  CHECK(r.rounds[0].rows[2].fighters.find("zeus")->health == 75);
  CHECK(r.final.find("zeus")->health == 43);  // 25, then 14 + 18
}

// ---------- 2026-12-28: a strike on a staggered fighter, the seed fuse, and the arena edge ----------

namespace {
// Demeter (Tier 1, Hoarfrost at `startup`) against a staggerable Zeus at 1.2 m, optionally by a wall.
Report hoarfrost(Int startup, const char* steps, const char* arena = R"({ "strata": [], "sections": {}, "walls": {} })") {
  Json k = kit("demeter");
  for (auto& m : k["moves"]) if (m["input"] == "3" && m["tier"] == 1 && m["kind"] == "strike") m["startup"] = startup;
  Json f = Json{{"schemaVersion", 1}, {"id", "t"}, {"title", "t"}, {"rules", rules()}, {"roundMode", "phases"},
                {"fighters", Json::array({fighter("demeter", 1), fighter("zeus", 1)})}, {"arena", j(arena)},
                {"rounds", Json::array({Json{{"name", "R"}, {"steps", j(steps)}}})}};
  f["fighters"][0]["kit"] = k;
  const Loaded l = resolveFight(f, UNBOUNDED_ROOT);
  return validateFight(l.fight, l.rules, l.kits);
}
}  // namespace

TEST_CASE("Stagger: a second strike knocks them down, so no startup can loop it") {
  const Report r = hoarfrost(18, R"([
    { "n": 1, "actor": "demeter", "input": "3", "outcome": "hit" },
    { "n": 2, "actor": "demeter", "input": "3", "outcome": "hit" }
  ])");
  CHECK(r.errors.empty());
  const auto& rows = r.rounds[0].rows;
  CHECK(rows[0].fighters.find("zeus")->state == "stagger");
  CHECK(rows[1].fighters.find("zeus")->state == "downed");
  CHECK(r.final.find("zeus")->health == 84);  // normal damage, not a conversion
  // A third can't touch him on the ground.
  CHECK_FALSE(hoarfrost(18, R"([
    { "n": 1, "actor": "demeter", "input": "3", "outcome": "hit" },
    { "n": 2, "actor": "demeter", "input": "3", "outcome": "hit" },
    { "n": 3, "actor": "demeter", "input": "3", "outcome": "hit" }
  ])").errors.empty());
}

TEST_CASE("Seeds: the fuse lets a normal sidestep off, and catches only the slow") {
  const char* steps = R"([
    { "n": 1, "actor": "demeter", "input": "R1" },
    { "n": 2, "actor": "demeter", "input": "3" },
    { "n": 3, "actor": "x", "input": "sidestep" },
    { "n": 4, "actor": "demeter", "input": "R1" },
    { "n": 5, "actor": "x", "input": "sidestep" }
  ])";
  auto health = [&](const char* id) {
    Json x = fighter(id, 1);
    x["id"] = "x";
    return runWith(Json::array({fighter("demeter", 6), x}), j(steps)).final.find("x")->health;
  };
  CHECK(health("zeus") == 100);    // clear in 15f of the 20f fuse
  CHECK(health("kronus") == 82);   // his sidestep never clears the seed: Summer thorns, 18
}

TEST_CASE("Stagger: with a wall behind them, the second strike splats") {
  const Report r = hoarfrost(18, R"([
    { "n": 1, "actor": "demeter", "input": "3", "outcome": "hit" },
    { "n": 2, "actor": "demeter", "input": "3", "outcome": "hit", "env": { "wall": "W" } }
  ])", R"({ "strata": [], "sections": {}, "walls": { "W": { "state": "intact" } } })");
  CHECK(r.errors.empty());
  CHECK(r.final.find("zeus")->state == "wallSplat");
}

TEST_CASE("Arena edge: nobody backs away forever") {
  // 4 m apart in a 6 m arena: 1 m of floor behind each. Back dashes stop at the edge.
  Json ru = rules();
  Json f = Json{{"schemaVersion", 1}, {"id", "t"}, {"title", "t"}, {"rules", ru}, {"roundMode", "phases"}, {"distance", 4000}, {"arenaLength", 6000},
                {"fighters", Json::array({fighter("demeter", 1), fighter("zeus", 1)})}, {"arena", j(R"({ "strata": [], "sections": {}, "walls": {} })")},
                {"rounds", Json::array({Json{{"name", "R"}, {"steps", j(R"([
                  { "n": 1, "actor": "demeter", "input": "back dash" }, { "n": 2, "actor": "demeter", "input": "back dash" }, { "n": 3, "actor": "demeter", "input": "back dash" }
                ])")}}})}};
  const Loaded l = resolveFight(f, UNBOUNDED_ROOT);
  Session s(l.fight, l.rules, l.kits);
  s.beginRound("R");
  for (const auto& st : l.fight.rounds[0].steps) s.step(st);
  CHECK(*s.view("demeter").room == 0);
  CHECK(*s.view("zeus").room == 1000);
}

// ---------- 2026-12-28: presses ----------

namespace {
Report presses(const char* steps) { return runWith(Json::array({fighter("leonidas", 2), fighter("zeus", 1)}), j(steps)); }
const char* kStagger = R"({ "n": 1, "actor": "zeus", "input": "1" }, { "n": 2, "actor": "leonidas", "input": "3", "interrupts": true, "outcome": "hit" })";
Report afterStagger(const std::string& step) { return presses((std::string("[") + kStagger + ", " + step + "]").c_str()); }
}  // namespace

TEST_CASE("Presses: a press on the frame any strike lands gets back a quarter of its damage") {
  CHECK(presses(R"([{ "n": 1, "actor": "leonidas", "input": "2", "outcome": "hit" }])").final.find("zeus")->health == 88);
  CHECK(presses(R"([{ "n": 1, "actor": "leonidas", "input": "2", "outcome": "hit", "hitPress": true }])").final.find("zeus")->health == 91);
}

TEST_CASE("Presses: a frame with a press takes 2f off a stagger, and one press a frame counts") {
  CHECK(afterStagger(R"({ "n": 3, "actor": "leonidas", "input": "2", "outcome": "hit", "mash": 3 })").errors.empty());         // 14f in 14f
  CHECK_FALSE(afterStagger(R"({ "n": 3, "actor": "leonidas", "input": "2", "outcome": "hit", "mash": 4 })").errors.empty());   // free on 12: he can block
  CHECK(afterStagger(R"({ "n": 3, "actor": "leonidas", "input": "2", "outcome": "block", "mash": 4 })").errors.empty());
  CHECK_FALSE(afterStagger(R"({ "n": 3, "actor": "leonidas", "input": "2", "outcome": "hit", "mash": 15 })").errors.empty());  // 15 presses can't fit in 14f
}

TEST_CASE("Presses: still pressing on the way out leaves the masher open") {
  CHECK(afterStagger(R"({ "n": 3, "actor": "leonidas", "input": "2", "outcome": "hit", "mash": 5, "overpress": true, "counterHit": true })").errors.empty());
  CHECK_FALSE(afterStagger(R"({ "n": 3, "actor": "leonidas", "input": "2", "outcome": "block", "mash": 5, "overpress": true })").errors.empty());
}

TEST_CASE("Presses: Kronus's 18f grab still lands on a masher, who can only break it once they're out") {
  auto grab = [](const char* target, const std::string& extra) {
    Json x = fighter(target, 2);
    x["id"] = "x";
    return runWith(Json::array({fighter("kronus", 2), x}), j((R"([{ "n": 1, "actor": "kronus", "input": "f+2", "outcome": "hit" },
      { "n": 2, "actor": "kronus", "input": "3", )" + extra + " }]").c_str())).errors.empty();
  };
  CHECK(grab("zeus", R"("outcome": "hit")"));
  CHECK(grab("zeus", R"("outcome": "hit", "mash": 5)"));          // free on 10, but 8f isn't enough to step or jab
  CHECK_FALSE(grab("hermes", R"("outcome": "hit", "mash": 5)"));  // his sidestep is clear in 7f
  CHECK(grab("hermes", R"("outcome": "hit", "mash": 3)"));
}

TEST_CASE("Presses: a timed block stops a strike on a stagger, never a throw, and a masher can't use it") {
  const Report r = afterStagger(R"({ "n": 3, "actor": "leonidas", "input": "2", "outcome": "block", "timedBlock": true })");
  CHECK(r.errors.empty());
  CHECK(r.final.find("zeus")->health == 100);
  CHECK_FALSE(r.final.find("zeus")->state.has_value());
  CHECK_FALSE(afterStagger(R"({ "n": 3, "actor": "leonidas", "input": "1+2", "outcome": "block", "timedBlock": true })").errors.empty());
  CHECK_FALSE(afterStagger(R"({ "n": 3, "actor": "leonidas", "input": "2", "outcome": "block", "timedBlock": true, "mash": 1 })").errors.empty());
  CHECK_FALSE(presses(R"([{ "n": 1, "actor": "leonidas", "input": "2", "outcome": "block", "timedBlock": true }])").errors.empty());
}
