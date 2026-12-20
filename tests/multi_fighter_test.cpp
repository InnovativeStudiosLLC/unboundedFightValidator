// §6a: multi-fighter prerequisites — per-pair advantage, facing, conditions as data, kit passives,
// zones and bodies blocking. Built against the trio fight (Fight Ledger No. 3).
#include "helpers.hpp"

using namespace ub;
using namespace ub::test;
using V = std::vector<std::string>;

namespace {

Json start(const char* extra = "{}") {
  Json s = j(R"({ "health": 100, "guard": 100, "exhaustion": 0 })");
  s.update(j(extra));
  return s;
}
Json fighter(const char* id, const char* kitName, Int tier, const char* group, const char* extra = "{}") {
  return Json{{"id", id}, {"kit", kit(kitName)}, {"tier", tier}, {"group", group}, {"start", start(extra)}};
}
// Zeus (Tier 0) and Leonidas against Ponos, Penia and Momus (Tier 2), per-pair advantage on.
Json trio() {
  return Json::array({fighter("zeus", "zeus", 0, "lakedaimon"), fighter("leonidas", "leonidas", 0, "lakedaimon", R"({ "present": false })"),
                      fighter("ponos", "ponos", 2, "trio"), fighter("penia", "penia", 2, "trio"), fighter("momus", "momus", 2, "trio")});
}
Report fight(const Json& fighters, const Json& steps, const RunOptions& opts = {}, bool perPair = true) {
  Json f = Json::object();
  f["schemaVersion"] = 1;
  f["id"] = "t";
  f["title"] = "t";
  f["status"] = "test";
  f["roundMode"] = "phases";
  if (perPair) f["advantage"] = "perPair";
  f["rules"] = rules();
  f["fighters"] = fighters;
  f["arena"] = j(R"({ "strata": [{ "layer": 1, "crackLimit": 3 }], "sections": {}, "walls": {} })");
  f["rounds"] = Json::array({Json{{"name", "Test"}, {"steps", steps}}});
  const Loaded l = resolveFight(f, UNBOUNDED_ROOT);
  return validateFight(l.fight, l.rules, l.kits, opts);
}
const Snapshot& last(const Report& r, const char* id) { return *r.rounds.back().rows.back().fighters.find(id); }
bool has(const std::vector<std::string>& v, const std::string& x) { return std::find(v.begin(), v.end(), x) != v.end(); }

}  // namespace

TEST_CASE("per-pair advantage: Penia's hit leaves Zeus +5 on Ponos and minus on her") {
  const Report r = fight(trio(), j(R"([
    { "n": 1, "actor": "zeus", "input": "1", "target": "ponos", "outcome": "hit", "advVs": { "zeus": { "ponos": 5 }, "ponos": { "zeus": -5 } } },
    { "n": 2, "actor": "penia", "input": "3", "target": "zeus", "outcome": "hit", "fromBehind": true,
      "advVs": { "zeus": { "ponos": 5, "penia": -2, "momus": null } } },
    { "n": 3, "actor": "zeus", "input": "1", "target": "ponos", "at": 5, "outcome": "hit" }
  ])"));
  CHECK(r.errors.empty());
  CHECK(*last(r, "zeus").advVs.find("penia") == -2);
}

TEST_CASE("per-pair advantage: a wrong pair claim is an ADVANTAGE_MISMATCH; advVs needs a per-pair fight") {
  const Report r = fight(trio(), j(R"([{ "n": 1, "actor": "zeus", "input": "1", "target": "ponos", "outcome": "hit", "advVs": { "zeus": { "ponos": 3 } } }])"));
  CHECK(codesAt(r) == V{"1:ADVANTAGE_MISMATCH"});
  const Report single = fight(trio(), j(R"([{ "n": 1, "actor": "zeus", "input": "1", "target": "ponos", "outcome": "hit", "advVs": { "zeus": { "ponos": 5 } } }])"), {}, false);
  CHECK(codesAt(single) == V{"1:ADVANTAGE_MISMATCH"});
  CHECK(contains(single.errors[0].message, "perPair"));
}

TEST_CASE("facing: an attack from behind can't be blocked or parried") {
  const Report blocked = fight(trio(), j(R"([{ "n": 1, "actor": "ponos", "input": "1", "target": "zeus", "fromBehind": true, "outcome": "block" }])"));
  CHECK(codesAt(blocked) == V{"1:REQUIREMENT_UNMET"});
  CHECK(contains(blocked.errors[0].message, "front arc"));
  const Report parried = fight(trio(), j(R"([
    { "n": 1, "actor": "ponos", "input": "2", "target": "zeus", "fromBehind": true },
    { "n": 2, "actor": "zeus", "input": "b+1", "target": "ponos", "interrupts": true, "outcome": "hit" }
  ])"));
  CHECK(codesAt(parried) == V{"2:REQUIREMENT_UNMET"});
}

TEST_CASE("Burden: hits place it dormant, R1 activates it at +2f per stack, hitting Ponos clears it") {
  const Report r = fight(trio(), j(R"([
    { "n": 1, "actor": "ponos", "input": "1", "target": "zeus", "outcome": "hit", "claims": { "zeus": { "burden": 1, "burdenActive": 0 } } },
    { "n": 2, "actor": "zeus", "input": "1", "target": "ponos", "startup": 9, "outcome": "block", "claims": { "zeus": { "burden": 1 } } },
    { "n": 3, "actor": "ponos", "input": "1", "target": "zeus", "outcome": "hit" },
    { "n": 4, "actor": "ponos", "input": "R1", "target": "zeus", "claims": { "zeus": { "burden": 2, "burdenActive": 2 } } },
    { "n": 5, "actor": "ponos", "input": "1", "target": "zeus", "outcome": "hit", "claims": { "zeus": { "burden": 3, "burdenActive": 2 } } },
    { "n": 6, "actor": "zeus", "input": "1", "target": "ponos", "startup": 13, "outcome": "hit", "claims": { "zeus": { "burden": 0 } } }
  ])"));
  CHECK(r.errors.empty());
  CHECK(!last(r, "zeus").stacks.contains("burden"));
}

TEST_CASE("Burden: stacks over 3 are lost, and an empty trigger whiffs (8% Exhaustion)") {
  const Report r = fight(trio(), j(R"([
    { "n": 1, "actor": "ponos", "input": "R1", "target": "zeus", "claims": { "ponos": { "exhaustion": 8 } } },
    { "n": 2, "actor": "ponos", "input": "1", "target": "zeus", "outcome": "hit" },
    { "n": 3, "actor": "ponos", "input": "1", "target": "zeus", "outcome": "hit" },
    { "n": 4, "actor": "ponos", "input": "1", "target": "zeus", "outcome": "hit" },
    { "n": 5, "actor": "ponos", "input": "1", "target": "zeus", "outcome": "hit", "claims": { "zeus": { "burden": 3 } } }
  ])"));
  CHECK(r.errors.empty());
  CHECK(contains(r.rounds[0].rows[0].result, "finds nothing"));
  CHECK(contains(r.rounds[0].rows[4].result, "1 over the cap lost"));
}

TEST_CASE("Want: needs a deficit, doubles the next condition and is spent") {
  const Report full = fight(trio(), j(R"([{ "n": 1, "actor": "penia", "input": "R1", "target": "zeus" }])"));
  CHECK(!has(last(full, "zeus").conditions, "Want"));
  CHECK(last(full, "penia").exhaustion == 8);
  const Report r = fight(trio(), j(R"([
    { "n": 1, "actor": "penia", "input": "3", "target": "zeus", "outcome": "hit", "claims": { "zeus": { "guard": 93 } } },
    { "n": 2, "actor": "penia", "input": "R1", "target": "zeus", "claims": { "zeus": { "condition": "Want" } } },
    { "n": 3, "actor": "penia", "input": "3", "target": "zeus", "outcome": "hit", "claims": { "zeus": { "guard": 79, "condition": "Want" } } },
    { "n": 4, "actor": "ponos", "input": "1", "target": "zeus", "outcome": "hit", "claims": { "zeus": { "burden": 2 } } }
  ])"));
  CHECK(r.errors.empty());
  CHECK(!has(last(r, "zeus").conditions, "Want"));
}

TEST_CASE("Στέρηση: hitting Penia costs the attacker 7% guard when they have no special resource") {
  const Report r = fight(trio(), j(R"([{ "n": 1, "actor": "zeus", "input": "1", "target": "penia", "outcome": "hit", "claims": { "zeus": { "guard": 93 }, "penia": { "health": 95 } } }])"));
  CHECK(r.errors.empty());
}

TEST_CASE("Citation: a cited input whiffing again is Indicted; Σφάλμα doubles it on a conditioned target") {
  const Report plain = fight(trio(), j(R"([
    { "n": 1, "actor": "zeus", "input": "R1", "expect": "empty" },
    { "n": 2, "actor": "momus", "input": "R1", "target": "zeus" },
    { "n": 3, "actor": "zeus", "input": "R1", "expect": "empty", "claims": { "zeus": { "indicted": 1, "condition": "Indicted", "exhaustion": 0 } } }
  ])"));
  CHECK(plain.errors.empty());
  const Report burdened = fight(trio(), j(R"([
    { "n": 1, "actor": "ponos", "input": "1", "target": "zeus", "outcome": "hit" },
    { "n": 2, "actor": "zeus", "input": "R1", "expect": "empty" },
    { "n": 3, "actor": "momus", "input": "R1", "target": "zeus" },
    { "n": 4, "actor": "zeus", "input": "R1", "expect": "empty", "claims": { "zeus": { "indicted": 2 } } }
  ])"));
  CHECK(burdened.errors.empty());
  const Report nothing = fight(trio(), j(R"([{ "n": 1, "actor": "momus", "input": "R1", "target": "zeus" }])"));
  CHECK(contains(nothing.rounds[0].rows[0].result, "hasn't whiffed"));
}

TEST_CASE("Shame: Public Verdict needs two conditions; the parry is disabled (a whiff) until a clean hit") {
  const Report early = fight(trio(), j(R"([
    { "n": 1, "actor": "ponos", "input": "1", "target": "zeus", "outcome": "hit" },
    { "n": 2, "actor": "momus", "input": "3", "target": "zeus" }
  ])"));
  CHECK(!has(last(early, "zeus").conditions, "Shame"));
  const Report r = fight(trio(), j(R"([
    { "n": 1, "actor": "ponos", "input": "1", "target": "zeus", "outcome": "hit" },
    { "n": 2, "actor": "zeus", "input": "R1", "expect": "empty" },
    { "n": 3, "actor": "momus", "input": "R1", "target": "zeus" },
    { "n": 4, "actor": "zeus", "input": "R1", "expect": "empty" },
    { "n": 5, "actor": "momus", "input": "3", "target": "zeus", "claims": { "zeus": { "condition": "Shame" } } },
    { "n": 6, "actor": "zeus", "input": "b+1", "claims": { "zeus": { "exhaustion": 8, "condition": "Shame" } } },
    { "n": 7, "actor": "momus", "input": "1", "target": "zeus", "outcome": "perfect-guard" },
    { "n": 8, "actor": "zeus", "input": "1", "target": "momus", "outcome": "hit" }
  ])"));
  CHECK(codesAt(r) == V{"7:REQUIREMENT_UNMET"});
  CHECK(contains(r.rounds[0].rows[5].result, "disabled by Shame"));
  CHECK(!has(last(r, "zeus").conditions, "Shame"));
}

TEST_CASE("Error Compounded: f+1 launches only a target holding a condition") {
  const Report clean = fight(trio(), j(R"([{ "n": 1, "actor": "momus", "input": "f+1", "target": "zeus", "outcome": "hit", "advVs": { "momus": { "zeus": 2 } } }])"));
  CHECK(clean.errors.empty());
  const Report r = fight(trio(), j(R"([
    { "n": 1, "actor": "ponos", "input": "1", "target": "zeus", "outcome": "hit" },
    { "n": 2, "actor": "momus", "input": "f+1", "target": "zeus", "outcome": "hit", "claims": { "zeus": { "state": "launch" } } }
  ])"));
  CHECK(r.errors.empty());
}

TEST_CASE("Ζυγός: 3 active Burden is a hard KD at ×2.25, not stacked with a conversion; a body without Burden takes 16") {
  const Json build = j(R"([
    { "n": 1, "actor": "ponos", "input": "1", "target": "zeus", "outcome": "hit" },
    { "n": 2, "actor": "ponos", "input": "1", "target": "zeus", "outcome": "hit" },
    { "n": 3, "actor": "ponos", "input": "1", "target": "zeus", "outcome": "hit" },
    { "n": 4, "actor": "ponos", "input": "R1", "target": "zeus" },
    { "n": 5, "actor": "momus", "input": "f+1", "target": "zeus", "outcome": "hit" }
  ])");
  Json direct = build;
  direct.push_back(j(R"({ "n": 6, "actor": "ponos", "input": "d+3", "target": "zeus", "outcome": "hit", "claims": { "zeus": { "health": 39 } } })"));
  const Report r = fight(trio(), direct);
  CHECK(r.errors.empty());
  CHECK(contains(r.rounds[0].rows.back().result, "hardKD"));
  Json blocked = build;
  blocked.push_back(j(R"({ "n": 6, "actor": "ponos", "input": "d+3", "target": "zeus" })"));
  blocked.push_back(j(R"({ "n": 7, "actor": "leonidas", "input": "—", "resolves": "hit", "resolvesFor": "ponos", "bodyBlock": true,
                         "claims": { "leonidas": { "health": 84, "state": "downed" }, "zeus": { "health": 75, "state": "launch" } } })"));
  const Report b = fight(trio(), blocked);
  CHECK(b.errors.empty());
  CHECK(contains(b.rounds[0].rows.back().result, "bodies block"));
}

TEST_CASE("interrupts: a third party can interrupt an attack aimed at someone else") {
  const Report r = fight(trio(), j(R"([
    { "n": 1, "actor": "zeus", "input": "2", "target": "ponos" },
    { "n": 2, "actor": "penia", "input": "3", "target": "zeus", "interrupts": true, "outcome": "hit" }
  ])"));
  CHECK(r.errors.empty());
  CHECK(contains(r.rounds[0].rows[1].result, "interrupts Zeus's 2"));
}

TEST_CASE("presence: a fighter who hasn't entered isn't a default target") {
  const Report r = fight(Json::array({fighter("zeus", "zeus", 0, "z"), fighter("ponos", "ponos", 2, "trio"), fighter("penia", "penia", 2, "trio", R"({ "present": false })")}),
                         j(R"([{ "n": 1, "actor": "zeus", "input": "1", "outcome": "hit", "claims": { "ponos": { "health": 95 } } }])"));
  CHECK(r.errors.empty());
}

TEST_CASE("Κενό: untimed, the drain comes from zoneTick events; a tick outside a zone is an error") {
  const Report r = fight(trio(), j(R"([
    { "n": 1, "actor": "zeus", "input": "—", "events": [{ "type": "zoneTick", "fighter": "zeus", "amount": 3 }] },
    { "n": 2, "actor": "penia", "input": "d+3", "target": "zeus" },
    { "n": 3, "actor": "zeus", "input": "—", "events": [{ "type": "zoneTick", "fighter": "zeus", "amount": 3 }], "claims": { "zeus": { "guard": 97 } } }
  ])"));
  CHECK(codesAt(r) == V{"1:REQUIREMENT_UNMET"});
}

TEST_CASE("clock: Κενό drains 3% guard per second and ends at 600f") {
  RunOptions clock;
  clock.clock = true;
  const Report r = fight(trio(), j(R"([
    { "n": 1, "actor": "penia", "input": "d+3", "target": "zeus" },
    { "n": 2, "actor": "zeus", "input": "walk" },
    { "n": 3, "actor": "zeus", "input": "walk, walk, walk, walk, walk, walk, walk, walk, walk, walk, walk, walk, walk, walk, walk, walk, walk, walk, walk, walk" },
    { "n": 4, "actor": "zeus", "input": "—" }
  ])"),
                         clock);
  // 22f placing it plus a 30f walk: 52f at 3 guard/s = 2 (before regen starts at 60f without blocking).
  const Snapshot& early = *r.rounds[0].rows[2].fighters.find("zeus");
  CHECK(early.guard == 98);
  CHECK(has(early.marks, "in Κενό"));
  CHECK(contains(r.rounds[0].rows.back().result, "Κενό on Zeus ends"));
  CHECK(!has(last(r, "zeus").marks, "in Κενό"));
}

TEST_CASE("clock: dormant Burden clears after 180f without being hit") {
  RunOptions clock;
  clock.clock = true;
  const Report r = fight(trio(), j(R"([
    { "n": 1, "actor": "ponos", "input": "1", "target": "zeus", "outcome": "hit" },
    { "n": 2, "actor": "zeus", "input": "walk, walk, walk, walk, walk, walk, walk" },
    { "n": 3, "actor": "zeus", "input": "—", "claims": { "zeus": { "burden": 0 } } }
  ])"),
                         clock);
  CHECK(r.errors.empty());
}

TEST_CASE("Numb: Aspasia's Νάρκη numbs the arms; the next jab is a whiff and clears it") {
  const Report r = fight(Json::array({fighter("zeus", "zeus", 0, "z"), fighter("aspasia", "aspasia", 2, "a")}), j(R"([
    { "n": 1, "actor": "aspasia", "input": "f+1", "outcome": "hit", "claims": { "zeus": { "condition": "Numb:arms" } } },
    { "n": 2, "actor": "zeus", "input": "1+2", "outcome": "hit" },
    { "n": 3, "actor": "zeus", "input": "1", "claims": { "zeus": { "exhaustion": 8 } } }
  ])"));
  CHECK(r.errors.empty());
  CHECK(contains(r.rounds[0].rows[2].result, "disabled by Numb:arms"));
  CHECK(!has(last(r, "zeus").conditions, "Numb:arms"));
}

TEST_CASE("Zeus vs. Ponos, Penia & Momus passes untimed") {
  const Report r = runFixture("zeus-vs-ponos-penia-momus");
  CHECK(r.errors.empty());
  const Snapshot& z = *r.final.find("zeus");
  CHECK(z.health == 20);
  CHECK(*z.stacks.find("burden") == 3);
  CHECK(has(z.conditions, "Shame"));
  CHECK(r.final.find("leonidas")->health == 84);
}

TEST_CASE("Zeus vs. Ponos, Penia & Momus: the inputs alone reproduce the ledger") {
  const Loaded l = inputsOnly("zeus-vs-ponos-penia-momus");
  RunOptions noClaims;
  noClaims.checkClaims = false;
  const Report bare = validateFight(l.fight, l.rules, l.kits, noClaims);
  const Report full = runFixture("zeus-vs-ponos-penia-momus");
  CHECK(bare.errors.empty());
  CHECK(bare.final.find("zeus")->health == full.final.find("zeus")->health);
  CHECK(bare.final.find("zeus")->guard == full.final.find("zeus")->guard);
}
