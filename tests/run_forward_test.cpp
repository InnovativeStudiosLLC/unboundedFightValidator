// Phase 2: run forward. The ledger comes from inputs alone, and the beat clock applies the
// time-based rules (Exhaustion rest, guard regen, resource decay, Collapse).
#include "helpers.hpp"

using namespace ub;
using namespace ub::test;

namespace {

// Ledger rows, final state and arena, as JSON: everything a run computes, minus the issues.
Json ledger(const Report& r) {
  Json o = reportToJson(r);
  o.erase("errors");
  o.erase("warnings");
  o.erase("pass");
  return o;
}

const Snapshot& finalOf(const Report& r, const char* id) { return *r.final.find(id); }

}  // namespace

TEST_CASE("run forward: inputs alone reproduce the ledger the validator accepts") {
  for (const char* name : {"zeus-vs-bia", "zeus-vs-wraiths"}) {
    INFO(name);
    const Report validated = runFixture(name);
    REQUIRE(validated.pass);
    const Loaded in = inputsOnly(name);
    const Report forward = validateFight(in.fight, in.rules, in.kits, RunOptions{false, false});
    CHECK(forward.errors.empty());
    CHECK(ledger(forward) == ledger(validated));
  }
}

TEST_CASE("run forward: claims never change what's computed, with the clock on too") {
  const Report withClaims = runFixture("zeus-vs-bia", RunOptions{true, true});
  const Loaded in = inputsOnly("zeus-vs-bia");
  const Report sim = simulateFight(in.fight, in.rules, in.kits);
  CHECK(ledger(sim) == ledger(withClaims));
  CHECK(sim.errors.empty());
}

TEST_CASE("run forward: the simulator is deterministic") {
  const Loaded in = inputsOnly("zeus-vs-wraiths");
  CHECK(reportJsonText(simulateFight(in.fight, in.rules, in.kits)) == reportJsonText(simulateFight(in.fight, in.rules, in.kits)));
}

TEST_CASE("run forward: with claims off, wrong claims raise nothing") {
  MiniOpts o;
  o.options = RunOptions{false, false};
  const Report r = run(j(R"([{ "n": 1, "actor": "bia", "input": "f+1", "startup": 99, "outcome": "block", "adv": { "bia": 7 },
                               "claims": { "zeus": { "guard": 1 } } }])"), o);
  CHECK(r.errors.empty());
  CHECK(finalOf(r, "zeus").guard == 94);
}

TEST_CASE("clock off by default: rows carry no frame") {
  const Report r = runFixture("zeus-vs-bia");
  CHECK_FALSE(r.rounds.front().rows.front().frame.has_value());
}

TEST_CASE("clock: beat lengths (attack = startup + active + recovery; walk 30f; dash from the ratings)") {
  MiniOpts o;
  o.options = RunOptions{false, true};
  const Report r = run(j(R"([
    { "n": 1, "actor": "bia", "input": "f+1", "outcome": "block" },
    { "n": 2, "actor": "zeus", "input": "walk back" },
    { "n": 3, "actor": "bia", "input": "dash" },
    { "n": 4, "actor": "zeus", "input": "—" }])"), o);
  const auto& rows = r.rounds.front().rows;
  CHECK(*rows[0].frame == 0);
  CHECK(*rows[1].frame == 30);  // 12 startup + 2 active + 16 strike recovery
  CHECK(*rows[2].frame == 60);  // walk 30f
  CHECK(*rows[3].frame - *rows[2].frame > 0);  // Bia's dash length comes from her movement profile
}

TEST_CASE("clock: guard regenerates after 60f without blocking, at 10/s") {
  MiniOpts o;
  o.options = RunOptions{false, true};
  // Block ends at frame 30. Four walks: the last starts at 120, so 30 frames of regen (91–120) = 5.
  const Report r = run(j(R"([
    { "n": 1, "actor": "bia", "input": "f+1", "outcome": "block" },
    { "n": 2, "actor": "zeus", "input": "walk back" },
    { "n": 3, "actor": "zeus", "input": "walk back" },
    { "n": 4, "actor": "zeus", "input": "walk back" },
    { "n": 5, "actor": "zeus", "input": "walk back" }])"), o);
  CHECK(finalOf(r, "zeus").guard == 100 - 6 + 5);
}

TEST_CASE("clock: Winded halves guard regen; rest drains Exhaustion after 60f idle") {
  MiniOpts o;
  o.options = RunOptions{false, true};
  o.startZeus = j(R"({ "exhaustion": 70 })");
  const Report r = run(j(R"([
    { "n": 1, "actor": "bia", "input": "f+1", "outcome": "block" },
    { "n": 2, "actor": "zeus", "input": "walk back" },
    { "n": 3, "actor": "zeus", "input": "walk back" },
    { "n": 4, "actor": "zeus", "input": "walk back" },
    { "n": 5, "actor": "zeus", "input": "walk back" }])"), o);
  const Snapshot& z = finalOf(r, "zeus");
  CHECK(z.guard == 100 - 6 + 2);   // 30 frames at 5/s
  CHECK(z.exhaustion == 70 - 5);   // 30 frames at 10/s; blocking interrupted his rest
}

TEST_CASE("clock: walking doesn't interrupt rest; attacking does") {
  MiniOpts o;
  o.options = RunOptions{false, true};
  o.startBia = j(R"({ "exhaustion": 40 })");
  // Bia only walks: rest starts after 60f. Four walks = 90f ticked before the last → 30 rest frames = 5.
  const Report walked = run(j(R"([
    { "n": 1, "actor": "bia", "input": "walk in" }, { "n": 2, "actor": "bia", "input": "walk in" },
    { "n": 3, "actor": "bia", "input": "walk in" }, { "n": 4, "actor": "bia", "input": "walk in" }])"), o);
  CHECK(finalOf(walked, "bia").exhaustion == 35);
  const Report dashed = run(j(R"([
    { "n": 1, "actor": "bia", "input": "walk in" }, { "n": 2, "actor": "bia", "input": "dash" },
    { "n": 3, "actor": "bia", "input": "walk in" }, { "n": 4, "actor": "bia", "input": "walk in" }])"), o);
  CHECK(finalOf(dashed, "bia").exhaustion == 43);  // the dash costs 3 and restarts the 60f
}

TEST_CASE("clock: Momentum decays after 120f without contact, then every 60f") {
  MiniOpts o;
  o.options = RunOptions{false, true};
  o.startBia = j(R"({ "resources": { "momentum": 3 } })");
  Json steps = Json::array();
  for (int i = 1; i <= 8; ++i) steps.push_back(Json{{"n", i}, {"actor", "bia"}, {"input", "walk in"}});
  const Report r = run(steps, o);  // 210f ticked: losses at 120 and 180
  CHECK(*finalOf(r, "bia").resources.find("momentum") == 1);
}

TEST_CASE("clock: Collapse is 90f on one knee, then back at 60") {
  MiniOpts o;
  o.options = RunOptions{false, true};
  o.startBia = j(R"({ "exhaustion": 96 })");
  const Report r = run(j(R"([
    { "n": 1, "actor": "bia", "input": "f+1", "outcome": "whiff" },
    { "n": 2, "actor": "zeus", "input": "walk back" },
    { "n": 3, "actor": "zeus", "input": "walk back" },
    { "n": 4, "actor": "zeus", "input": "walk back" },
    { "n": 5, "actor": "zeus", "input": "walk back" }])"), o);
  const Snapshot& b = finalOf(r, "bia");
  CHECK(b.exhaustion == 60);
  CHECK(std::find(b.conditions.begin(), b.conditions.end(), "Winded") != b.conditions.end());
}

TEST_CASE("clock: the untimed warnings are replaced by provisional ones") {
  const Report r = runFixture("zeus-vs-bia", RunOptions{false, true});
  for (const auto& w : r.warnings) CHECK(w.code != IssueCode::UNTIMED);
  bool clockNote = false;
  for (const auto& w : r.warnings) if (w.code == IssueCode::PROVISIONAL && contains(w.message, "Clock on")) clockNote = true;
  CHECK(clockNote);
}
