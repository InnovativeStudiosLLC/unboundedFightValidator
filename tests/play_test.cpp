// Phase 3: fighters pick their own moves.
#include "helpers.hpp"

#include "unbounded/ai.hpp"

using namespace ub;
using namespace ub::test;

namespace {

Loaded matchup(Int zeusTier = 1, Int biaTier = 2) {
  Json f = Json::object();
  f["schemaVersion"] = 1;
  f["id"] = "play";
  f["title"] = "play";
  f["status"] = "AI";
  f["roundMode"] = "phases";
  f["rules"] = rules();
  f["fighters"] = Json::array({Json{{"id", "zeus"}, {"kit", zeus()}, {"tier", zeusTier}, {"start", j(R"({ "health": 100, "guard": 100, "exhaustion": 0 })")}},
                               Json{{"id", "bia"}, {"kit", bia()}, {"tier", biaTier}, {"start", j(R"({ "health": 100, "guard": 100, "exhaustion": 0 })")}}});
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

TEST_CASE("engine: moving clears frame advantage (Phase 3, 2026-12-20)") {
  const Report r = run(j(R"([
    { "n": 1, "actor": "bia", "input": "2", "outcome": "block", "adv": { "zeus": 8, "bia": -8 } },
    { "n": 2, "actor": "bia", "input": "walk back" }
  ])"));
  CHECK(r.errors.empty());
  CHECK(!r.rounds[0].rows.back().fighters.find("zeus")->adv);
  CHECK(!r.rounds[0].rows.back().fighters.find("bia")->adv);
}
