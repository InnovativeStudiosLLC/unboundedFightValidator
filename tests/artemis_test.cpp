// Artemis (2026-12-28): Σκοπός, an aimed shot that follows a sidestep until it's loosed.
#include "helpers.hpp"

#include "unbounded/ai.hpp"
#include "unbounded/batch.hpp"
#include "unbounded/movement.hpp"

using namespace ub;
using namespace ub::test;

namespace {

// How often Artemis's `move` beats an opponent who only ever sidesteps.
struct Rate { Int uses = 0, hits = 0; };
Rate against(const std::string& move, const std::string& opponent) {
  Matchup m = loadMatchup(UNBOUNDED_ROOT, {"artemis:2", opponent});
  Rate r;
  for (auto& [id, p] : m.profiles) {
    for (auto* t : {&p.neutral, &p.plus, &p.minus}) {
      *t = OrderedMap<Int>{};
      (*t)[id == "artemis" ? "attack" : "sidestep"] = 1;
    }
    p.adapt = 0;
    p.punishRate = 0;
    if (id == "artemis") { p.moves = OrderedMap<Int>{}; p.moves[move] = 1; }
  }
  PlayOptions o;
  o.seed = 7;
  const PlayResult out = play(m.loaded.fight, m.loaded.rules, m.loaded.kits, m.profiles, o);
  CHECK(out.illegal == 0);
  std::string before;  // only shots answered by a sidestep (not oki rolls or free hits)
  for (const auto& s : out.steps) {
    const std::string last = before;
    before = s.input;
    if (s.actor == std::optional<std::string>("artemis") && s.input == move && last == "sidestep") {
      ++r.uses;
      if (s.outcome == Outcome::Hit) ++r.hits;
    }
  }
  return r;
}

}  // namespace

TEST_CASE("Artemis Σκοπός: the aim follows a sidestep until release") {
  // 8f of flight: Zeus clears on frame 15, so no sidestep of his beats either release.
  for (const char* shot : {"R1", "R1~full"}) {
    const Rate zeus = against(shot, "zeus:1");
    CHECK(zeus.uses > 0);
    CHECK(zeus.hits == zeus.uses);
  }
  // Hermes clears on frame 7, inside the 8f.
  const Rate hermes = against("R1", "hermes:2");
  CHECK(hermes.uses > 0);
  CHECK(hermes.hits == 0);
}

TEST_CASE("Artemis: aimLock has to be a frame of the strike's own startup") {
  Json k = kit("artemis");
  for (auto& m : k["moves"]) if (m["input"] == "R1" && m.contains("aimLock")) m["aimLock"] = 20;
  MiniOpts o;
  o.biaKit = k;
  CHECK_THROWS(run(Json::array(), o));
}

TEST_CASE("Artemis: no hit is plus enough to guarantee her fastest strike") {
  const Json k = kit("artemis");
  Int fastest = 99, best = 0;
  for (const auto& m : k["moves"]) {
    if (m["kind"] != "strike" || m.contains("requires")) continue;
    fastest = std::min(fastest, m["startup"].get<Int>());
    best = std::max(best, m.value("onHit", Int{0}));
  }
  CHECK(best < fastest);
}

TEST_CASE("AI: a follow-up on a launched fighter in Collapse fits the launch window") {
  // Her 38f full draw is the first move slower than the 35f launch window. These seeds used to pick it.
  const Matchup m = loadMatchup(UNBOUNDED_ROOT, {"hermes:2", "artemis:2"});
  for (const int seed : {105, 1208, 7904, 7957}) {
    PlayOptions o;
    o.seed = static_cast<std::uint64_t>(seed);
    CHECK(play(m.loaded.fight, m.loaded.rules, m.loaded.kits, m.profiles, o).illegal == 0);
  }
}

TEST_CASE("Artemis: AI fights are legal and replay the same") {
  const Matchup m = loadMatchup(UNBOUNDED_ROOT, {"zeus:1", "artemis:2"});
  for (std::uint64_t seed = 1; seed <= 25; ++seed) {
    PlayOptions o;
    o.seed = seed;
    const PlayResult r = play(m.loaded.fight, m.loaded.rules, m.loaded.kits, m.profiles, o);
    CHECK(r.illegal == 0);
    CHECK(r.how != "stalled");
    const PlayResult again = play(m.loaded.fight, m.loaded.rules, m.loaded.kits, m.profiles, o);
    CHECK(again.winner == r.winner);
    CHECK(again.frames == r.frames);
  }
}
