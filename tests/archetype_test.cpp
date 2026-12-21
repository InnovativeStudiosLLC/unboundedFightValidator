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
  CHECK(throwShare("grappler") > 2 * throwShare("zoner"));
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
