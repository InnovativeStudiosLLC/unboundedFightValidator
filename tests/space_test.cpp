// Space and movement: baselines × ratings, the two accelerations, the wall-splat range gate, and the
// floor grid (area cracks, multi-level slams, craters and lips).
#include "helpers.hpp"

#include "unbounded/movement.hpp"
#include "unbounded/space.hpp"

using namespace ub;
using namespace ub::test;

namespace {
MovementProfile profileOf(const char* kitName) {
  return deriveMovement(parseRules(rules()).movementBaseline, parseKit(kit(kitName)).movement);
}
MovementProfile withRatings(const char* json) {
  MovementRatings r = parseKit([&] { Json k = bia(); k["movement"] = j(json); return k; }()).movement;
  return deriveMovement(parseRules(rules()).movementBaseline, r);
}
Map arena() { return loadMap(std::string(UNBOUNDED_ROOT) + "/fixtures/maps/greek-arena.json"); }
}  // namespace

// ---------- movement ----------

TEST_CASE("movement: Notion lever ratings scale the baseline (Zeus dashes in, Kronus walks)") {
  const MovementProfile z = profileOf("zeus"), k = profileOf("kronus"), b = profileOf("wraith");  // the wraith has no ratings: baseline
  CHECK(z.forwardDash.distance == 1920);  // rating 7: 120% further…
  CHECK(z.forwardDash.frames < b.forwardDash.frames);  // …and sooner
  CHECK(k.forwardDash.frames > b.forwardDash.frames);
  CHECK(b.forwardDash.frames == 16);  // baseline lands on the authored 16f
  CHECK(b.sidestep.frames == 16);
  CHECK(b.backDash.frames == 20);
  CHECK(z.walkForward == Fixed::fromInt(18));
  CHECK(k.walkForward == Fixed::fromInt(27));
  CHECK_FALSE(k.hasAir);
  CHECK(b.sidestep.distance == 600);
  CHECK(z.lightReach == 1400);
  CHECK(k.lightReach == 1560);
}

TEST_CASE("movement: Kronus's sidestep never clears a linear attack; the baseline clears on frame 10") {
  CHECK_FALSE(profileOf("kronus").sidestep.clearFrame.has_value());
  CHECK(profileOf("wraith").sidestep.clearFrame == std::optional<Int>(10));
}

TEST_CASE("movement: burst moves the same sidestep out of the way sooner (the Lili sidestep)") {
  const MovementProfile slow = withRatings(R"({ "ratings": { "burst": 0 } })");
  const MovementProfile fast = withRatings(R"({ "ratings": { "burst": 10 } })");
  REQUIRE(slow.sidestep.distance == fast.sidestep.distance);
  REQUIRE(slow.sidestep.peak == fast.sidestep.peak);
  CHECK(*fast.sidestep.clearFrame < *slow.sidestep.clearFrame);  // out of the way sooner…
  CHECK(fast.sidestep.frames < slow.sidestep.frames);            // …and done sooner
  CHECK(fast.sidestep.travelled.back() == 600);  // same distance either way
  CHECK(slow.sidestep.travelled.back() == 600);
}

TEST_CASE("movement: acceleration changes how long crossing the arena takes, not top speed") {
  const MovementProfile slow = withRatings(R"({ "ratings": { "acceleration": 0 } })");
  const MovementProfile fast = withRatings(R"({ "ratings": { "acceleration": 10 } })");
  CHECK(slow.run == fast.run);
  CHECK(fast.crossFrames < slow.crossFrames);
}

TEST_CASE("movement: per-character overrides replace the rating-derived value") {
  const MovementProfile p = withRatings(R"({ "ratings": { "sidestep": 3 }, "overrides": { "sidestepDistance": 900, "burstFrames": 2.5 } })");
  CHECK(p.sidestep.distance == 900);
  CHECK(p.burstFrames == Fixed{25000});
  CHECK_THROWS_WITH(withRatings(R"({ "overrides": { "teleport": 1 } })"), Catch::Contains("unknown field"));
  CHECK_THROWS_WITH(withRatings(R"({ "ratings": { "speed": 1 } })"), Catch::Contains("unknown lever"));
}

// ---------- the wall-splat range gate ----------

TEST_CASE("range gate: Zeus vs. Bia #33 — Spent, Bia can't reach the splat (27f > 25f)") {
  const Report r = runFixture("zeus-vs-bia");
  const auto& row = r.rounds[2].rows;
  const auto it = std::find_if(row.begin(), row.end(), [](const LedgerRow& x) { return stepText(x.step) == "33"; });
  REQUIRE(it != row.end());
  CHECK(contains(it->result, "out of range (closes 840 mm in 16f, then 1 at 11f: 27f > 25f)"));
  CHECK(r.pass);
}

TEST_CASE("range gate: movement cancels at any frame (decided 2026-12-19)") {
  CHECK(parseRules(rules()).movementBaseline.dashCancelPercent == 0);
}

TEST_CASE("range gate: converting an out-of-range splat is a WINDOW_MISS; fresh, the same follow-up fits") {
  const char* steps = R"([
    { "n": 1, "actor": "bia", "input": "1+2", "outcome": "hit", "env": { "wall": "W" } },
    { "n": 2, "actor": "bia", "input": "1", "outcome": "hit" }
  ])";
  MiniOpts spent;
  spent.arena = j(R"({ "walls": { "W": { "state": "intact" } } })");
  spent.startBia = j(R"({ "exhaustion": 80 })");
  const Report out = run(j(steps), spent);
  REQUIRE(codes(out) == std::vector<std::string>{"WINDOW_MISS"});
  CHECK(contains(out.errors[0].message, "can't reach Zeus's wallSplat"));

  MiniOpts fresh;
  fresh.arena = spent.arena;
  const Report in = run(j(steps), fresh);
  CHECK(in.errors.empty());
  CHECK(contains(in.rounds[0].rows[0].result, "in range (closes 840 mm in 13f, then 1 at 9f: 22f ≤ 25f)"));
}

// ---------- floor grid ----------

TEST_CASE("maps: every map loads, and ledger sections sit on the grid") {
  for (const char* name : {"greek-arena", "labour-site", "ruined-parthenon", "ashen-valley"}) {
    const Map m = loadMap(std::string(UNBOUNDED_ROOT) + "/fixtures/maps/" + name + ".json");
    for (const auto& [id, p] : m.starts) CHECK(inside(m, p));
    for (const auto& [id, cell] : m.sections) CHECK(m.cellAt(cell.first, cell.second) != nullptr);
  }
  const Map site = loadMap(std::string(UNBOUNDED_ROOT) + "/fixtures/maps/labour-site.json");
  CHECK(site.sections.find("A") != nullptr);
  CHECK(site.threshold(*site.cellAt(5, 5)) == 3);  // standard ground: Section A's 3 cracks
}

TEST_CASE("map: the Greek Arena loads; walls are the edge and the columns") {
  const Map m = arena();
  CHECK(m.cols == 10);
  CHECK(m.columns.size() == 6);
  CHECK(inside(m, Point{0, 0}));
  CHECK_FALSE(inside(m, Point{9000, 9000}));
  CHECK(nearestWall(m, Point{0, 0}) == 8000);  // nearest column: 8.5 m out, 0.5 m radius
}

TEST_CASE("floor: cracks are per cell — a slam cracks only where it lands") {
  Map m = arena();
  crackAt(m, Point{1000, 1000}, CrackProfile{1, 0});
  CHECK(m.cellAt(5, 5)->cracks == 1);
  CHECK(m.cellAt(4, 5)->cracks == 0);
}

TEST_CASE("floor: a radius-1 slam cracks the 3×3 block around the impact") {
  Map m = arena();
  const CrackResult r = crackAt(m, Point{1000, 1000}, CrackProfile{1, 1});
  CHECK(r.cracked.size() == 9);
  CHECK(m.cellAt(4, 4)->cracks == 1);
  CHECK(m.cellAt(6, 6)->cracks == 1);
  CHECK(m.cellAt(7, 7)->cracks == 0);
}

TEST_CASE("floor: marble breaks on the 5th crack into a 10 m basin with lip walls") {
  Map m = arena();
  for (int i = 0; i < 4; ++i) CHECK(crackAt(m, Point{1000, 1000}, CrackProfile{}).crateredAt.empty());
  const CrackResult r = crackAt(m, Point{1000, 1000}, CrackProfile{});
  REQUIRE(r.crateredAt.size() == 1);
  CHECK(r.lipWallsAdded == 20);  // a 5×5 block has 20 outer cell edges
  for (Int row = 3; row <= 7; ++row)
    for (Int col = 3; col <= 7; ++col) {
      CHECK(m.cellAt(col, row)->layer == 2);
      CHECK(m.cellAt(col, row)->crater);
    }
  CHECK(m.cellAt(2, 5)->layer == 1);
  CHECK(nearestWall(m, Point{1000, 1000}) == 5000);  // the lip is now the nearest wall
}

TEST_CASE("floor: a big slam punches through more than one layer") {
  Map m = arena();
  m.cellAt(5, 5)->material = "standard";  // 3 cracks, then layer 2 takes 2
  const CrackResult r = crackAt(m, Point{1000, 1000}, CrackProfile{5, 0});
  CHECK(r.crateredAt.size() == 2);        // layer 1 at 3 cracks, then 2 carried cracks break layer 2
  CHECK(m.cellAt(5, 5)->layer == 3);
  CHECK(m.cellAt(5, 5)->cracks == 0);
}

TEST_CASE("geometry: exact integer distances") {
  CHECK(isqrt(0) == 0);
  CHECK(isqrt(15) == 3);
  CHECK(isqrt(16) == 4);
  CHECK(distance(Point{0, 0}, Point{3000, 4000}) == 5000);
  CHECK(distanceToSegment(Point{500, 700}, Segment{{0, 0}, {1000, 0}, ""}) == 700);
  CHECK(distanceToSegment(Point{-300, -400}, Segment{{0, 0}, {1000, 0}, ""}) == 500);
}
