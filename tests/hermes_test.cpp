// Hermes (2026-12-28): Μεταγραφή (the teleport), Ταχύτης (the dash-cancel) and b+2's dodge crumple.
#include "helpers.hpp"

#include "unbounded/batch.hpp"

using namespace ub;
using namespace ub::test;

namespace {

// Zeus vs. Hermes. The mini-fight helper calls the second fighter "bia"; here that body runs Hermes's kit.
MiniOpts hermes(std::optional<Int> distance = std::nullopt) {
  MiniOpts o;
  o.biaKit = kit("hermes");
  o.distance = distance;
  return o;
}
std::string errors(const Report& r) {
  std::string s;
  for (const auto& e : r.errors) s += e.message + "\n";
  return s;
}
const Snapshot& after(const Report& r, std::size_t row, const char* who = "bia") { return *r.rounds[0].rows[row].fighters.find(who); }

}  // namespace

TEST_CASE("Hermes teleport: through an attack it's a read, and a heavy leaves time to launch") {
  // f+2 lands on 20, active 2, whiff recovery 32: it ends on 54. Timed to vanish as it lands, he's free on 24.
  const Report r = run(j(R"([
    { "n": 1, "actor": "zeus", "input": "f+2" },
    { "n": 2, "actor": "bia", "input": "f+R1", "startup": 8, "resolves": "whiff" },
    { "n": 3, "actor": "bia", "input": "f+2", "at": 30, "outcome": "hit" }
  ])"), hermes(1600));
  INFO(errors(r));
  CHECK(r.pass);
  CHECK(contains(r.rounds[0].rows[1].result, "behind Zeus on a read (4f arrival)"));
  CHECK(after(r, 1).exhaustion == 3);
  CHECK(after(r, 1).distVs.find("zeus") != nullptr);
  CHECK(*after(r, 1).distVs.find("zeus") == 800);
}

TEST_CASE("Hermes teleport: a blind one that's early isn't a read, and one still in startup is caught") {
  const char* steps = R"([
    { "n": 1, "actor": "zeus", "input": "f+2" },
    { "n": 2, "actor": "bia", "input": "f+R1", "resolves": "whiff", "delay": 0 }
  ])";
  const Report early = run(j(steps), hermes(1600));
  CHECK(early.pass);
  CHECK(contains(early.rounds[0].rows[1].result, "(10f arrival)"));
  CHECK(*after(early, 1).adv == 32);  // 54 − 22

  // Starting 12f in, the attack lands on his 8th frame: still startup.
  Json late = j(steps);
  late[1]["delay"] = 12;
  CHECK(contains(errors(run(late, hermes(1600))), "during the startup"));
  late[1]["delay"] = 11;
  CHECK(run(late, hermes(1600)).pass);
}

TEST_CASE("Hermes teleport: a jab thrown from +1 or better catches it") {
  const Report r = run(j(R"([
    { "n": 1, "actor": "bia", "input": "1", "outcome": "block" },
    { "n": 2, "actor": "zeus", "input": "1", "at": 1 },
    { "n": 3, "actor": "bia", "input": "f+R1", "resolves": "whiff" }
  ])"), hermes());
  CHECK(contains(errors(r), "f+R1 can't evade 1"));
}

TEST_CASE("Hermes teleport: distances (behind within 2 widths, else in front, and away)") {
  const auto gapAfter = [](const char* input, Int from) {
    const Report r = run(Json::array({Json{{"n", 1}, {"actor", "bia"}, {"input", input}}}), hermes(from));
    INFO(errors(r));
    CHECK(r.pass);
    return std::make_pair(*after(r, 0).distVs.find("zeus"), contains(r.rounds[0].rows[0].result, "behind"));
  };
  CHECK(gapAfter("f+R1", 1600) == std::make_pair(Int{800}, true));
  CHECK(gapAfter("f+R1", 2000) == std::make_pair(Int{800}, false));
  CHECK(gapAfter("f+R1", 4000) == std::make_pair(Int{1600}, false));
  CHECK(gapAfter("b+R1", 1000) == std::make_pair(Int{2600}, false));
}

TEST_CASE("Hermes dash-cancel: +2 on contact for 3%, nothing extra on whiff, Tier 2 only") {
  const Report hit = run(j(R"([{ "n": 1, "actor": "bia", "input": "1~dash", "outcome": "hit", "adv": { "bia": 6 }, "claims": { "bia": { "exhaustion": 3 } } }])"), hermes(1100));
  INFO(errors(hit));
  CHECK(hit.pass);
  CHECK(*after(hit, 0).distVs.find("zeus") == 800);
  CHECK(run(j(R"([{ "n": 1, "actor": "bia", "input": "1~dash", "outcome": "block", "adv": { "bia": 1 }, "claims": { "bia": { "exhaustion": 7 } } }])"), hermes()).pass);
  CHECK(run(j(R"([{ "n": 1, "actor": "bia", "input": "1~dash", "outcome": "whiff", "claims": { "bia": { "exhaustion": 8 } } }])"), hermes()).pass);
  MiniOpts t1 = hermes();
  t1.biaTier = 1;
  CHECK(contains(errors(run(j(R"([{ "n": 1, "actor": "bia", "input": "1~dash", "outcome": "hit" }])"), t1)), "unlocks at Tier 2"));
}

TEST_CASE("Hermes dash-cancel: blocked pressure ends itself once he's Winded") {
  Json steps = Json::array();
  for (int n = 1; n <= 9; ++n) steps.push_back(Json{{"n", n}, {"actor", "bia"}, {"input", "1~dash"}, {"outcome", "block"}});
  const Report r = run(steps, hermes());
  INFO(errors(r));
  CHECK(r.pass);
  CHECK(after(r, 6).exhaustion == 49);
  CHECK(after(r, 7).exhaustion == 56);  // rep 8: Winded
  CHECK(*after(r, 7).adv == 1);         // it started Fresh
  CHECK(*after(r, 8).adv == -1);
}

TEST_CASE("Hermes dash-cancel: no light is ever plus enough to guarantee his fastest strike") {
  const Json k = kit("hermes");
  Int fastest = 99, best = 0;
  for (const auto& m : k["moves"]) {
    if (m["kind"] != "strike" || m.contains("requires")) continue;
    fastest = std::min(fastest, m["startup"].get<Int>());
    if (m.contains("onContact")) best = std::max(best, m["onHit"].get<Int>());
  }
  CHECK(best == 7);
  CHECK(best < fastest);  // otherwise light~dash, light is an infinite
}

TEST_CASE("Hermes b+2: crumples only if it dodged something") {
  const Report dodged = run(j(R"([
    { "n": 1, "actor": "bia", "input": "b+2" },
    { "n": 2, "actor": "zeus", "input": "1", "outcome": "whiff" },
    { "n": 3, "actor": "bia", "input": "—", "resolves": "hit", "claims": { "zeus": { "state": "crumple" } } }
  ])"), hermes());
  INFO(errors(dodged));
  CHECK(dodged.pass);
  CHECK(run(j(R"([{ "n": 1, "actor": "bia", "input": "b+2", "outcome": "hit", "adv": { "bia": 2 }, "claims": { "zeus": { "state": null } } }])"), hermes()).pass);
}

TEST_CASE("Hermes: the best route off his launcher is 42, not 37") {
  const Report heavy = run(j(R"([{ "n": 1, "actor": "bia", "input": "f+2", "outcome": "hit" }, { "n": 2, "actor": "bia", "input": "2", "outcome": "hit" }])"), hermes());
  const Report launcher = run(j(R"([{ "n": 1, "actor": "bia", "input": "f+2", "outcome": "hit" }, { "n": 2, "actor": "bia", "input": "f+2", "outcome": "hit" }])"), hermes());
  CHECK(heavy.pass);
  CHECK(launcher.pass);
  CHECK(100 - after(heavy, 1, "zeus").health == 37);
  CHECK(100 - after(launcher, 1, "zeus").health == 42);
}

TEST_CASE("Hermes: AI fights are legal, and an emitted fight replays to the same result") {
  const Matchup m = loadMatchup(UNBOUNDED_ROOT, {"zeus:1", "hermes:2"});
  Int teleports = 0;
  for (std::uint64_t seed = 1; seed <= 60; ++seed) {
    PlayOptions o;
    o.seed = seed;
    const PlayResult r = play(m.loaded.fight, m.loaded.rules, m.loaded.kits, m.profiles, o);
    INFO("seed " << seed << "\n" << errors(r.report));
    CHECK(r.illegal == 0);
    CHECK(r.how != "stalled");
    for (const auto& s : r.steps) teleports += contains(s.input, "R1") ? 1 : 0;
    if (seed > 10) continue;
    Json fight = m.fight;
    Json steps = Json::array();
    for (const auto& s : r.steps) steps.push_back(stepToJson(s));
    fight["rounds"] = Json::array({Json{{"name", "Round 1"}, {"steps", steps}}});
    const Loaded l = resolveFight(fight, std::string(UNBOUNDED_ROOT) + "/fixtures/fights");
    const Report again = simulateFight(l.fight, l.rules, l.kits);
    CHECK(again.pass);
    CHECK(again.final.find("zeus")->health == r.report.final.find("zeus")->health);
    CHECK(again.final.find("hermes")->health == r.report.final.find("hermes")->health);
  }
  CHECK(teleports > 0);
}
