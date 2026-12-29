// Phase 3: fighters pick their own moves.
#include "helpers.hpp"

#include <set>

#include "unbounded/ai.hpp"

using namespace ub;
using namespace ub::test;

namespace {

Loaded matchup(Int zeusTier = 1, Int biaTier = 2, bool mirror = false) {
  Json f = Json::object();
  f["schemaVersion"] = 1;
  f["id"] = "play";
  f["title"] = "play";
  f["status"] = "AI";
  f["roundMode"] = "phases";
  f["distance"] = 2000;
  f["rules"] = rules();
  f["fighters"] = Json::array({Json{{"id", "zeus"}, {"kit", zeus()}, {"tier", zeusTier}, {"start", j(R"({ "health": 100, "guard": 100, "exhaustion": 0 })")}},
                               Json{{"id", mirror ? "zeus2" : "bia"}, {"kit", mirror ? zeus() : bia()}, {"tier", mirror ? zeusTier : biaTier}, {"start", j(R"({ "health": 100, "guard": 100, "exhaustion": 0 })")}}});
  Json sections = Json::object();
  for (int i = 1; i <= 9; ++i) sections["F" + std::to_string(i)] = j(R"({ "layer": 1, "cracks": 0 })");
  f["arena"] = Json{{"strata", j(R"([{ "layer": 1, "crackLimit": 3 }, { "layer": 2, "crackLimit": 3 }])")}, {"sections", sections}, {"walls", Json::object()}};
  f["rounds"] = Json::array({Json{{"name", "Round 1"}, {"steps", Json::array()}}});
  return resolveFight(f, UNBOUNDED_ROOT);
}
OrderedMap<Profile> profiles() {
  OrderedMap<Profile> p;
  p.set("zeus", parseProfile(fixture("fixtures/profiles/zeus.json")));
  p.set("bia", parseProfile(fixture("fixtures/profiles/bia.json")));
  return p;
}
PlayResult playSeed(std::uint64_t seed, Int frames = 3600) {
  const Loaded l = matchup();
  PlayOptions o;
  o.seed = seed;
  o.roundFrames = frames;
  return play(l.fight, l.rules, l.kits, profiles(), o);
}
std::string inputs(const PlayResult& r) {
  std::string s;
  for (const auto& st : r.steps) s += st.actor.value_or("-") + ":" + st.input + ";";
  return s;
}

}  // namespace

TEST_CASE("Rng: PCG32 matches the reference sequence (seed 42, stream 54)") {
  Rng r(42, 54);
  const std::uint32_t expected[] = {0xa15c02b7u, 0x7b47f409u, 0xba1d3330u, 0x83d2f293u, 0xbfa4784bu, 0xcbed606eu};
  for (std::uint32_t e : expected) CHECK(r.next() == e);
}

TEST_CASE("Rng: below stays in range; weighted follows the weights and returns -1 when all are zero") {
  Rng r(7);
  for (int i = 0; i < 1000; ++i) {
    const Int v = r.below(13);
    CHECK((v >= 0 && v < 13));
  }
  CHECK(r.weighted({0, 0, 0}) == -1);
  for (int i = 0; i < 100; ++i) CHECK(r.weighted({0, 5, 0}) == 1);
}

TEST_CASE("Phase 3 done-when: Zeus vs. Bia plays to a result with no scripted inputs, legally, for every seed") {
  for (std::uint64_t seed = 1; seed <= 25; ++seed) {
    const PlayResult r = playSeed(seed);
    INFO("seed " << seed);
    CHECK(r.illegal == 0);
    CHECK((r.how == "KO" || r.how == "time-out" || r.how == "draw"));
    CHECK(!r.steps.empty());
    if (r.how == "KO") CHECK((r.winner == "zeus" || r.winner == "bia"));
  }
}

TEST_CASE("Parry: connects wherever the strike it catches reaches (Zeus mirror, every seed legal)") {
  // b+1 has 1400 mm reach; it used to be rejected when it caught a 1700 mm heavy from 1600 mm away.
  const Loaded l = matchup(1, 1, true);
  OrderedMap<Profile> p;
  p.set("zeus", parseProfile(fixture("fixtures/profiles/zeus.json")));
  p.set("zeus2", parseProfile(fixture("fixtures/profiles/zeus.json")));
  for (std::uint64_t seed = 1; seed <= 60; ++seed) {
    PlayOptions o;
    o.seed = seed;
    o.roundFrames = 3600;
    const PlayResult r = play(l.fight, l.rules, l.kits, p, o);
    INFO("seed " << seed);
    CHECK(r.illegal == 0);
  }
}

TEST_CASE("Phase 3: deterministic per seed") {
  const PlayResult a = playSeed(11), b = playSeed(11), c = playSeed(12);
  CHECK(inputs(a) == inputs(b));
  CHECK(a.winner == b.winner);
  CHECK(a.frames == b.frames);
  CHECK(inputs(a) != inputs(c));
}

TEST_CASE("Phase 3: the AI's steps replay to the same ledger through the engine") {
  const PlayResult r = playSeed(7);
  Loaded l = matchup();
  l.fight.rounds[0].steps = r.steps;
  const Report replay = simulateFight(l.fight, l.rules, l.kits);
  CHECK(replay.errors.empty());
  REQUIRE(replay.rounds[0].rows.size() == r.report.rounds[0].rows.size());
  CHECK(replay.final.find("zeus")->health == r.report.final.find("zeus")->health);
  CHECK(replay.final.find("bia")->health == r.report.final.find("bia")->health);
}

TEST_CASE("Phase 3: knockdown advantage is a mix-up, not a guaranteed punish") {
  for (std::uint64_t seed = 1; seed <= 25; ++seed) {
    const PlayResult r = playSeed(seed);
    for (std::size_t i = 1; i < r.steps.size(); ++i) {
      const bool rose = r.steps[i - 1].input == "rise" || r.steps[i - 1].input == "quick-rise";
      const bool punished = r.steps[i].note && r.steps[i].note->rfind("punish at", 0) == 0;
      INFO("seed " << seed << " step " << i + 1);
      CHECK(!(rose && punished));
    }
  }
}

TEST_CASE("Phase 3: a time-out goes to the higher share of health") {
  const PlayResult r = playSeed(3, 100);
  CHECK((r.how == "time-out" || r.how == "draw" || r.how == "KO"));
  if (r.how == "time-out") {
    const Int z = r.report.final.find("zeus")->health, b = r.report.final.find("bia")->health;
    CHECK(r.winner == (z > b ? "zeus" : "bia"));
  }
  CHECK(r.frames >= 100);
}

TEST_CASE("Session: stepping a fixture one step at a time gives the same report as validateFight") {
  for (const char* name : {"zeus-vs-bia", "zeus-vs-kronus", "zeus-vs-leonidas", "zeus-vs-zelus", "zeus-vs-wraiths", "zeus-vs-ponos-penia-momus"}) {
  INFO(name);
  const Loaded l = loadFight(std::string(UNBOUNDED_ROOT) + "/fixtures/fights/" + name + ".json");
  const Report whole = validateFight(l.fight, l.rules, l.kits);
  Session s(l.fight, l.rules, l.kits, RunOptions{});
  for (const Round& round : l.fight.rounds) {
    s.beginRound(round);
    for (const Step& st : round.steps) s.step(st);
    s.endRound();
  }
  const Report stepped = s.finish();
  CHECK(reportJsonText(stepped) == reportJsonText(whole));
  }
}

// ---------- engine rules from Jacob's 2026-12-20 notes ----------
namespace {
Report duel(const char* steps, bool distance = true, RunOptions o = {}) {
  Loaded l = matchup();
  if (distance) l.fight.distance = 2000;
  Json js = j(steps);
  Json f = Json::object();
  f["schemaVersion"] = 1;
  f["id"] = "t";
  f["title"] = "t";
  f["status"] = "test";
  f["roundMode"] = "phases";
  f["rules"] = rules();
  f["fighters"] = Json::array({Json{{"id", "zeus"}, {"kit", zeus()}, {"tier", 1}, {"start", j(R"({ "health": 100, "guard": 100, "exhaustion": 0 })")}},
                               Json{{"id", "bia"}, {"kit", bia()}, {"tier", 2}, {"start", j(R"({ "health": 100, "guard": 100, "exhaustion": 0 })")}}});
  if (distance) f["distance"] = 2000;
  f["arena"] = j(R"({ "strata": [{ "layer": 1, "crackLimit": 3 }], "sections": { "F1": { "layer": 1, "cracks": 0 } }, "walls": {} })");
  f["rounds"] = Json::array({Json{{"name", "R"}, {"steps", js}}});
  const Loaded l2 = resolveFight(f, UNBOUNDED_ROOT);
  return validateFight(l2.fight, l2.rules, l2.kits, o);
}
const Snapshot& at(const Report& r, std::size_t row, const char* id) { return *r.rounds[0].rows[row].fighters.find(id); }
}  // namespace

TEST_CASE("advantage shrinks by the frames a movement takes (it isn't wiped)") {
  const Report r = duel(R"([
    { "n": 1, "actor": "bia", "input": "walk in" },
    { "n": 2, "actor": "bia", "input": "walk in" },
    { "n": 3, "actor": "bia", "input": "2", "outcome": "block", "adv": { "zeus": 8, "bia": -8 } },
    { "n": 4, "actor": "zeus", "input": "sidestep" }
  ])", false);
  CHECK(r.errors.empty());
  // Zeus's sidestep is 19f: +8 is gone.
  CHECK(at(r, 3, "zeus").adv == std::optional<Int>(0));
  const Report shortMove = duel(R"([
    { "n": 1, "actor": "bia", "input": "2", "outcome": "block" },
    { "n": 2, "actor": "zeus", "input": "guard" }
  ])", false);
  CHECK(at(shortMove, 1, "zeus").adv == std::optional<Int>(8));  // a 0f token spends nothing
}

TEST_CASE("1-D distance: walks and dashes change the gap, contact pushes apart, and reach is checked") {
  const Report far = duel(R"([{ "n": 1, "actor": "zeus", "input": "1", "outcome": "hit" }])");
  CHECK(codesAt(far) == std::vector<std::string>{"1:REQUIREMENT_UNMET"});
  CHECK(contains(far.errors[0].message, "can't reach"));
  const Report r = duel(R"([
    { "n": 1, "actor": "zeus", "input": "walk in, walk in" },
    { "n": 2, "actor": "zeus", "input": "1", "outcome": "hit" },
    { "n": 3, "actor": "bia", "input": "back dash" },
    { "n": 4, "actor": "zeus", "input": "dash" }
  ])");
  CHECK(r.errors.empty());
  CHECK(*at(r, 0, "zeus").distVs.find("bia") == 2000 - 1080);  // 2 × 30f × 18 mm/f
  CHECK(*at(r, 1, "zeus").distVs.find("bia") == 920 + 400);    // pushback
  CHECK(*at(r, 2, "zeus").distVs.find("bia") == 1320 + 720);   // Bia's back dash (rated 1: 720 mm)
  CHECK(*at(r, 3, "bia").distVs.find("zeus") == 800);          // Zeus's 1920 mm dash stops at the bodies touching
}

TEST_CASE("clash: attacks whose active frames meet both cancel at 0/0; ones that don't meet can't clash") {
  const Report r = duel(R"([
    { "n": 1, "actor": "zeus", "input": "1" },
    { "n": 2, "actor": "bia", "input": "1", "outcome": "clash" }
  ])", false);
  CHECK(r.errors.empty());
  CHECK(contains(r.rounds[0].rows[1].result, "clashes"));
  CHECK(at(r, 1, "zeus").adv == std::optional<Int>(0));
  CHECK(at(r, 1, "zeus").exhaustion == 4);
  CHECK(at(r, 1, "bia").health == 100);
  const Report miss = duel(R"([
    { "n": 1, "actor": "zeus", "input": "2" },
    { "n": 2, "actor": "bia", "input": "1", "outcome": "clash" }
  ])", false);
  CHECK(codesAt(miss) == std::vector<std::string>{"2:REQUIREMENT_UNMET"});
}

TEST_CASE("throw break: the break frame sets advantage (12 = 0/0); window and button are checked") {
  const Report fast = duel(R"([{ "n": 1, "actor": "bia", "input": "1+2", "outcome": "broken", "breakFrame": 8, "breakInput": "1+2" }])", false);
  CHECK(fast.errors.empty());
  CHECK(at(fast, 0, "zeus").adv == std::optional<Int>(4));
  CHECK(at(fast, 0, "zeus").health == 100);
  CHECK(at(fast, 0, "bia").exhaustion == 4);
  const Report slow = duel(R"([{ "n": 1, "actor": "bia", "input": "1+2", "outcome": "broken", "breakFrame": 18 }])", false);
  CHECK(at(slow, 0, "bia").adv == std::optional<Int>(6));
  CHECK(codesAt(duel(R"([{ "n": 1, "actor": "bia", "input": "1+2", "outcome": "broken", "breakFrame": 3 }])", false)) ==
        std::vector<std::string>{"1:REQUIREMENT_UNMET"});
  CHECK(codesAt(duel(R"([{ "n": 1, "actor": "bia", "input": "1+2", "outcome": "broken", "breakFrame": 10, "breakInput": "1" }])", false)) ==
        std::vector<std::string>{"1:REQUIREMENT_UNMET"});
  CHECK(codesAt(duel(R"([{ "n": 1, "actor": "bia", "input": "1", "outcome": "broken", "breakFrame": 10 }])", false)) ==
        std::vector<std::string>{"1:REQUIREMENT_UNMET"});
}

TEST_CASE("oki: no throws on a downed fighter, only ground hits; stay down keeps them down; hard KD has no quick-rise") {
  const char* kd = R"({ "n": 1, "actor": "zeus", "input": "d+2", "outcome": "hit" })";
  auto with = [&](const char* rest) { return duel((std::string("[") + kd + "," + rest + "]").c_str(), false); };
  CHECK(contains(with(R"({ "n": 2, "actor": "bia", "input": "rise" }, { "n": 3, "actor": "zeus", "input": "1+2", "outcome": "hit" })").errors.empty() ? "ok" : "bad", "ok"));
  const Report thrown = with(R"({ "n": 2, "actor": "zeus", "input": "1+2", "outcome": "hit" })");
  CHECK(codesAt(thrown) == std::vector<std::string>{"2:REQUIREMENT_UNMET"});
  CHECK(contains(thrown.errors[0].message, "can't be thrown"));
  const Report mid = with(R"({ "n": 2, "actor": "zeus", "input": "1", "outcome": "hit" })");
  CHECK(contains(mid.errors[0].message, "doesn't hit a downed fighter"));
  const Report ground = with(R"({ "n": 2, "actor": "bia", "input": "stay down" }, { "n": 3, "actor": "zeus", "input": "d+1", "outcome": "hit" })");
  CHECK(ground.errors.empty());
  const Report qr = with(R"({ "n": 2, "actor": "bia", "input": "quick-rise" })");
  CHECK(codesAt(qr) == std::vector<std::string>{"2:REQUIREMENT_UNMET"});
}

TEST_CASE("Phase 3 AI: clashes, throw breaks and every wake-up option happen across seeds") {
  Int clashes = 0, breaks = 0;
  std::set<std::string> wake;
  for (std::uint64_t seed = 1; seed <= 40; ++seed) {
    const PlayResult r = playSeed(seed);
    for (const auto& st : r.steps) {
      if (st.outcome == Outcome::Clash) ++clashes;
      if (st.outcome == Outcome::Broken) ++breaks;
      if (st.input == "stay down" || st.input == "back roll" || st.input == "side roll" || st.input == "rise" || st.input == "quick-rise") wake.insert(st.input);
    }
  }
  CHECK(clashes > 0);
  CHECK(breaks > 0);
  CHECK(wake.size() == 5);
}

TEST_CASE("Spacing: off unless a profile asks, and legal when both fighters use it") {
  const Matchup plain = loadMatchup(UNBOUNDED_ROOT, {"demeter:1", "zeus:1"});
  CHECK(plain.profiles.find("zeus")->reactRate == 0);
  CHECK(plain.profiles.find("zeus")->outranged.empty());
  std::vector<Override> o;
  for (const char* id : {"demeter", "zeus"}) {
    o.push_back({std::string(id) + ".profile.outranged", j(R"({ "walk": 40, "sidestep": 30, "block": 25 })")});
    o.push_back({std::string(id) + ".profile.outranging", j(R"({ "attack": 50, "stance": 20, "backdash": 15 })")});
    o.push_back({std::string(id) + ".profile.reactRate", Json(60)});
  }
  const Matchup m = loadMatchup(UNBOUNDED_ROOT, {"demeter:1", "zeus:1"}, o);
  bool reacted = false;
  for (std::uint64_t seed = 1; seed <= 40; ++seed) {
    PlayOptions po;
    po.seed = seed;
    const PlayResult r = play(m.loaded.fight, m.loaded.rules, m.loaded.kits, m.profiles, po);
    CHECK(r.illegal == 0);
    CHECK(r.how != "stalled");
    for (const auto& [k, n] : r.provisional) if (k.rfind("ai.react", 0) == 0) reacted = true;
  }
  CHECK(reacted);
}
