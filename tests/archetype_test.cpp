// Archetype testing: role-weighted profiles that play any kit.
#include <algorithm>

#include "helpers.hpp"

#include "unbounded/ai.hpp"
#include "unbounded/batch.hpp"
#include "unbounded/validator.hpp"

using namespace ub;
using namespace ub::test;

namespace {

BatchResult run(const Matchup& m, Int count) {
  BatchOptions o;
  o.count = count;
  return runBatch(m.loaded.fight, m.loaded.rules, m.loaded.kits, m.profiles, o);
}
bool hasRole(const std::vector<std::string>& r, const char* x) { return std::find(r.begin(), r.end(), x) != r.end(); }

}  // namespace

TEST_CASE("Archetypes: roles are derived from a move's frames, hit state and kind") {
  MoveOption jab;
  jab.kind = "strike";
  jab.startup = 9;
  jab.onBlock = 1;
  const auto j = deriveRoles(jab);
  CHECK(hasRole(j, "poke"));
  CHECK(hasRole(j, "plus"));
  CHECK(hasRole(j, "safe"));
  CHECK_FALSE(hasRole(j, "heavy"));

  MoveOption launcher;
  launcher.kind = "strike";
  launcher.startup = 18;
  launcher.onBlock = -14;
  launcher.hitState = "launch";
  launcher.reach = 1600;
  const auto l = deriveRoles(launcher);
  CHECK(hasRole(l, "heavy"));
  CHECK(hasRole(l, "launcher"));
  CHECK(hasRole(l, "unsafe"));
  CHECK(hasRole(l, "long"));

  MoveOption grab;
  grab.kind = "throw";
  grab.startup = 12;
  CHECK(deriveRoles(grab) == std::vector<std::string>{"throw"});
}

TEST_CASE("Archetypes: kit:tier@archetype plays the kit with the archetype profile; the kit's roles override derived ones") {
  const Matchup m = loadMatchup(UNBOUNDED_ROOT, {"zeus:1@grappler", "bia:2"});
  CHECK(m.profiles.find("zeus")->id == "grappler");
  CHECK(m.profiles.find("bia")->id == "bia");
  CHECK(m.loaded.kits.find("zeus")->archetypes == std::vector<std::string>{"whiff-punisher", "fundamentalist"});
  CHECK_THROWS(loadMatchup(UNBOUNDED_ROOT, {"zeus:1@../zeus", "bia:2"}));
  CHECK_THROWS(loadMatchup(UNBOUNDED_ROOT, {"zeus:1@nope", "bia:2"}));
}

TEST_CASE("Archetypes: the profile changes how the same kit plays (the grappler throws, the brawler attacks)") {
  auto throwShare = [](const char* a) {
    const Matchup m = loadMatchup(UNBOUNDED_ROOT, {std::string("kronus:2@") + a, "zeus:1@baseline"});
    const BatchResult r = run(m, 100);
    Int throws = 0, total = 0;
    for (const auto& [input, n] : r.fighters.find("kronus")->inputs) {
      total += n;
      for (const auto& mv : m.loaded.kits.find("kronus")->moves)
        if (mv.input == input && mv.kind == "throw") { throws += n; break; }
    }
    return 1000 * throws / std::max<Int>(1, total);
  };
  CHECK(2 * throwShare("grappler") > 3 * throwShare("zoner"));  // 1.85x over 5,000 seeds (2026-12-28)
}

TEST_CASE("Archetypes: every archetype plays every roster kit to a result with legal steps (small sample)") {
  const char* kits[] = {"zeus:1", "bia:2", "leonidas:2", "zelus:2", "kronus:2"};
  const char* archetypes[] = {"brawler", "fundamentalist", "grappler", "trickster", "whiff-punisher", "zoner"};
  for (const char* k : kits)
    for (const char* a : archetypes) {
      const std::string opp = std::string(k) == "zeus:1" ? "bia:2@baseline" : "zeus:1@baseline";
      INFO(k << "@" << a << " vs " << opp);
      const BatchResult r = run(loadMatchup(UNBOUNDED_ROOT, {std::string(k) + "@" + a, opp}), 30);
      CHECK(r.illegalFights == 0);
      CHECK(r.stalled == 0);
    }
}

// ---------- simulator gaps (2026-12-21) ----------

namespace {
Json fighter(const char* id, Int tier) {
  return Json{{"id", id}, {"kit", kit(id)}, {"tier", tier}, {"start", j(R"({ "health": 100, "guard": 100, "exhaustion": 0 })")}};
}
bool rowSays(const Report& r, std::size_t i, const char* text) { return r.rounds[0].rows[i].result.find(text) != std::string::npos; }
}  // namespace

TEST_CASE("Hold: a strike blocked in Hold returns its guard damage to the attacker; moving ends Hold") {
  const Report r = runWith(Json::array({fighter("zeus", 1), fighter("leonidas", 2)}), j(R"([
    { "n": 1, "actor": "leonidas", "input": "R1" },
    { "n": 2, "actor": "zeus", "input": "2", "target": "leonidas", "outcome": "block" },
    { "n": 3, "actor": "leonidas", "input": "sidestep" }
  ])"));
  CHECK(r.errors.empty());
  CHECK(r.final.find("zeus")->guard == 90);       // Zeus's 2: 10 guard damage, returned
  CHECK(r.final.find("leonidas")->guard == 100);  // blocking in Hold costs him no guard (Move Grid, 2026-12-15)   // and Leonidas still takes it
  CHECK(rowSays(r, 1, "returns 10 guard damage to Zeus"));
  CHECK(rowSays(r, 2, "ends (moved)"));
  CHECK(r.final.find("leonidas")->inStates.empty());
}

TEST_CASE("Armour: a hit absorbed by armour does its damage but not its hit state") {
  const Report r = runWith(Json::array({fighter("zeus", 1), fighter("bia", 2)}), j(R"([
    { "n": 1, "actor": "bia", "input": "2" },
    { "n": 2, "actor": "zeus", "input": "2", "target": "bia", "outcome": "absorbed" },
    { "n": 3, "actor": "bia", "input": "—", "resolves": "hit" }
  ])"));
  CHECK(r.errors.empty());
  CHECK(rowSays(r, 1, "absorbed"));
  CHECK_FALSE(rowSays(r, 1, "launch"));
  CHECK(rowSays(r, 2, "2 hits"));
}

TEST_CASE("Tracking: rules.tracking.roles makes those moves track unless the kit says otherwise") {
  Matchup m = loadMatchup(UNBOUNDED_ROOT, {"zeus:1", "bia:2"});
  auto heavyTracks = [&](const Rules& rules) {
    Session s(m.loaded.fight, rules, m.loaded.kits);
    s.beginRound("R");
    bool heavy = false, poke = false;
    for (const auto& o : s.options("zeus")) {
      if (o.input == "f+2") heavy = o.tracks;
      if (o.input == "1") poke = o.tracks;
    }
    return std::make_pair(heavy, poke);
  };
  CHECK(heavyTracks(m.loaded.rules) == std::make_pair(false, false));  // the default: none track
  Rules r = m.loaded.rules;
  r.trackingRoles = {"heavy"};
  CHECK(heavyTracks(r) == std::make_pair(true, false));
}

TEST_CASE("AI: armour, evasion, stances and timed back dashes all show up in play, legally") {
  const BatchResult bia = run(loadMatchup(UNBOUNDED_ROOT, {"bia:2@brawler", "zeus:1@baseline"}), 200);
  CHECK(bia.illegalFights == 0);
  CHECK(bia.provisional.find("ai.armour: a strike landing in the armour frames is absorbed; the armoured move lands") != nullptr);
  const BatchResult leo = run(loadMatchup(UNBOUNDED_ROOT, {"leonidas:2@fundamentalist", "zeus:1@baseline"}), 200);
  CHECK(leo.illegalFights == 0);
  CHECK(leo.fighters.find("leonidas")->inputs.find("R1") != nullptr);  // enters Hold
  CHECK(leo.provisional.find("ai.backdash: an attack landing before the back dash leaves its reach catches it mid-dash") != nullptr);
}

TEST_CASE("Hold: on the clock it ends after 90 frames and costs 2% Exhaustion a second") {
  Matchup m = loadMatchup(UNBOUNDED_ROOT, {"zeus:1", "leonidas:2@fundamentalist"});
  Session s(m.loaded.fight, m.loaded.rules, m.loaded.kits);
  s.beginRound("R");
  auto stepOf = [](const char* actor, const char* input) {
    Step st;
    st.actor = actor;
    st.input = input;
    return st;
  };
  s.step(stepOf("leonidas", "R1"));
  s.step(stepOf("zeus", "walk in"));  // the clock runs on steps: walk tokens are 30f
  s.settle();
  CHECK(s.view("leonidas").snap.inStates == std::vector<std::string>{"hold"});
  s.step(stepOf("zeus", "walk in"));
  s.step(stepOf("zeus", "walk in"));
  s.step(stepOf("zeus", "walk in"));
  s.settle();
  const FighterView v = s.view("leonidas");
  CHECK(v.snap.inStates.empty());
  CHECK(v.snap.exhaustion >= 2);
  CHECK(s.finish().errors.empty());
}
