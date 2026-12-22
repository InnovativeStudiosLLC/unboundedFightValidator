// Match selection: the excitement score.
#include "helpers.hpp"

#include "unbounded/highlight.hpp"
#include "unbounded/io.hpp"
#include "unbounded/validator.hpp"

using namespace ub;
using namespace ub::test;

namespace {

LedgerRow row(Int frame, Int a, Int b, const std::string& result = "") {
  LedgerRow r;
  r.frame = frame;
  r.result = result;
  r.fighters["a"].health = a;
  r.fighters["b"].health = b;
  return r;
}

PlayResult fight(std::vector<LedgerRow> rows, const std::string& winner) {
  PlayResult p;
  p.winner = winner;
  p.frames = *rows.back().frame;
  p.report.start = row(0, 100, 100).fighters;
  p.report.final = rows.back().fighters;
  p.report.rounds.push_back(ReportRound{"Round 1", std::move(rows), std::nullopt, ""});
  return p;
}

}  // namespace

TEST_CASE("Highlight: comeback, lead changes, close finish and events come from the ledger") {
  const Highlight h = scoreHighlight(fight({row(100, 100, 60), row(300, 40, 60, "guard break → stagger"), row(500, 40, 30),
                                            row(1200, 10, 0, "x hits for 30; section F1 craters → groundBounce")},
                                           "a"));
  CHECK(h.deficit == 20);
  CHECK(h.leads == 2);
  CHECK(h.winnerHealth == 10);
  CHECK(h.quietFrames == 700);
  CHECK(*h.events.find("guard break") == 1);
  CHECK(*h.events.find("crater") == 1);
  CHECK(*h.events.find("ground bounce") == 1);
}

TEST_CASE("Highlight: a swinging fight outscores a one-sided one") {
  const Highlight swing = scoreHighlight(fight({row(200, 100, 50), row(400, 30, 50), row(600, 30, 20), row(900, 10, 0)}, "a"));
  const Highlight stomp = scoreHighlight(fight({row(200, 100, 70), row(400, 100, 40), row(600, 100, 10), row(900, 100, 0)}, "a"));
  CHECK(swing.score > stomp.score);
}

TEST_CASE("Highlight: an AI fight's written steps replay to the same ledger") {
  // Seed 68 has a delayed attack that lands through armour, which needs the step's "resolves".
  const Matchup m = loadMatchup(UNBOUNDED_ROOT, {"zeus:1", "bia:2"});
  PlayOptions o;
  o.seed = 68;
  const PlayResult r = play(m.loaded.fight, m.loaded.rules, m.loaded.kits, m.profiles, o);
  Json f = m.fight;
  Json steps = Json::array();
  for (const auto& s : r.steps) steps.push_back(stepToJson(s));
  f["rounds"][0]["steps"] = steps;
  const Loaded back = resolveFight(f, std::string(UNBOUNDED_ROOT) + "/fixtures/fights");
  const Report replay = validateFight(back.fight, back.rules, back.kits, RunOptions{false, true});
  CHECK(replay.errors.empty());
  for (const auto& [id, s] : r.report.final) CHECK(replay.final.find(id)->health == s.health);
}
