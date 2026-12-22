// Match selection. See highlight.hpp.
#include "unbounded/highlight.hpp"

#include <algorithm>
#include <string_view>

namespace ub {

namespace {

// The ledger's wording for the things worth watching (validator.cpp).
struct Event { const char* label; const char* text; };
constexpr Event kEvents[] = {
    {"guard break", "guard break"},  {"crater", " craters"},          {"wall break", " breaks"},
    {"launch", "→ launch"},          {"ground bounce", "→ groundBounce"}, {"wall splat", "→ wallSplat"},
    {"crumple", "→ crumple"},        {"conversion", "(conversion"},   {"interrupt", "interrupts "},
    {"clash", " clashes with "},     {"perfect guard", "Perfect Guard"},
};

Int count(std::string_view text, std::string_view what) {
  Int n = 0;
  for (auto at = text.find(what); at != std::string_view::npos; at = text.find(what, at + what.size())) ++n;
  return n;
}

Int clamp100(Int v) { return std::clamp<Int>(v, 0, 100); }

}  // namespace

Highlight scoreHighlight(const PlayResult& r, const HighlightWeights& w) {
  Highlight h;
  if (r.report.start.size() != 2) return h;
  const std::string a = r.report.start.begin()->first;
  const std::string b = (r.report.start.begin() + 1)->first;
  auto percent = [&](const OrderedMap<Snapshot>& snaps, const std::string& id) {
    const Snapshot* s = snaps.find(id);
    const Snapshot* s0 = r.report.start.find(id);
    return s && s0 && s0->health > 0 ? std::max<Int>(s->health, 0) * 100 / s0->health : 0;
  };

  Int leader = 0, lastHurt = 0, healthA = 100, healthB = 100;
  for (const auto& round : r.report.rounds) {
    for (const auto& row : round.rows) {
      const Int ha = percent(row.fighters, a), hb = percent(row.fighters, b);
      const Int now = ha > hb ? 1 : (hb > ha ? -1 : 0);
      if (now != 0 && leader != 0 && now != leader) ++h.leads;
      if (now != 0) leader = now;
      if (r.winner == a) h.deficit = std::max(h.deficit, hb - ha);
      if (r.winner == b) h.deficit = std::max(h.deficit, ha - hb);
      if (row.frame && (ha < healthA || hb < healthB)) {
        h.quietFrames = std::max(h.quietFrames, *row.frame - lastHurt);
        lastHurt = *row.frame;
      }
      healthA = ha;
      healthB = hb;
      for (const auto& e : kEvents)
        if (const Int n = count(row.result, e.text); n > 0) h.events[e.label] += n;
    }
  }
  h.quietFrames = std::max(h.quietFrames, r.frames - lastHurt);
  if (!r.winner.empty()) h.winnerHealth = percent(r.report.final, r.winner);

  Int seen = 0, kinds = 0;
  for (const auto& [k, n] : h.events) {
    seen += n;
    ++kinds;
  }
  Int landed = 0;  // different inputs that took health, both fighters
  for (const auto& [id, byInput] : r.damage)
    for (const auto& [input, d] : byInput)
      if (input != "—") ++landed;  // "—" is a step that resolves an earlier attack

  h.comeback = clamp100(h.deficit * 2);                                  // 50 points behind = full
  h.closeFinish = r.winner.empty() ? 0 : clamp100(100 - h.winnerHealth);
  h.leadChanges = clamp100(h.leads * 25);                                // 4 swaps = full
  h.moments = clamp100(seen * 6 + kinds * 10);
  h.variety = clamp100(landed * 8);
  h.downtime = clamp100((h.quietFrames - 240) / 6);                      // free up to 4 s, full at 14 s
  h.length = r.frames < 900 ? clamp100((900 - r.frames) / 6) : clamp100((r.frames - 2400) / 12);

  h.score = (h.comeback * w.comeback + h.closeFinish * w.closeFinish + h.leadChanges * w.leadChanges +
             h.moments * w.moments + h.variety * w.variety - h.downtime * w.downtime - h.length * w.length) /
            100;
  return h;
}

}  // namespace ub
