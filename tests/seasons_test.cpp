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

TEST_CASE("Seeds: dormant in Spring, live after the turn, and a grounded step bursts one") {
  const Report r = run(6, R"([
    { "n": 1, "actor": "demeter", "input": "R1" },
    { "n": 2, "actor": "demeter", "input": "3" },
    { "n": 3, "actor": "zeus", "input": "sidestep" },
    { "n": 4, "actor": "demeter", "input": "R1" },
    { "n": 5, "actor": "zeus", "input": "sidestep" }
  ])");
  CHECK(r.errors.empty());
  CHECK(r.rounds[0].rows[2].fighters.find("zeus")->health == 100);
  CHECK(r.final.find("zeus")->health == 82);  // Summer thorns: 18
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

TEST_CASE("A state marked noRepeat can't be chained: Hoarfrost's second hit gives no new stagger") {
  const Json steps = j(R"([{ "n": 1, "actor": "demeter", "input": "3", "outcome": "hit" }, { "n": 2, "actor": "demeter", "input": "3", "outcome": "hit" }])");
  for (const bool noRepeat : {false, true}) {
    Json k = kit("demeter");  // 18f, as it was when the loop was found
    for (auto& m : k["moves"]) if (m["input"] == "3" && m["tier"] == 1 && m["kind"] == "strike") m["startup"] = 18;
    Json ru = rules();
    ru["states"]["stagger"]["noRepeat"] = noRepeat;
    Json f = Json{{"schemaVersion", 1}, {"id", "t"}, {"title", "t"}, {"rules", ru}, {"roundMode", "phases"},
                  {"fighters", Json::array({fighter("demeter", 1), fighter("zeus", 1)})}, {"arena", j(R"({ "strata": [], "sections": {}, "walls": {} })")},
                  {"rounds", Json::array({Json{{"name", "R"}, {"steps", steps}}})}};
    f["fighters"][0]["kit"] = k;
    const Loaded l = resolveFight(f, UNBOUNDED_ROOT);
    const Report r = validateFight(l.fight, l.rules, l.kits);
    CHECK(r.errors.empty());
    CHECK(r.final.find("zeus")->health == 84);
    CHECK(r.final.find("zeus")->state.has_value() == !noRepeat);
  }
}
