// Phase 4: batch balance runs. See batch.hpp.
#include "unbounded/batch.hpp"

#include <algorithm>

namespace ub {

namespace {

void addMap(OrderedMap<Int>& into, const OrderedMap<Int>& part) {
  for (const auto& [k, n] : part) into[k] += n;
}

}  // namespace

BatchResult runBatch(const Fight& fight, const Rules& rules, const OrderedMap<Kit>& kits, const OrderedMap<Profile>& profiles,
                     const BatchOptions& opts) {
  BatchResult out;
  for (const auto& e : fight.fighters) out.fighters[e.id];
  PlayOptions po;
  po.roundFrames = opts.roundFrames;
  po.maxSteps = opts.maxSteps;
  po.ledger = false;
  for (Int i = 0; i < opts.count; ++i) {
    po.seed = opts.firstSeed + static_cast<std::uint64_t>(i);
    const PlayResult r = play(fight, rules, kits, profiles, po);
    BatchResult one;
    one.fights = 1;
    one.framesSum = one.framesMin = one.framesMax = r.frames;
    one.stepsSum = static_cast<Int>(r.steps.size());
    if (r.illegal > 0) {
      one.illegalFights = 1;
      one.illegalSeeds.push_back(po.seed);
    }
    if (r.how == "stalled") one.stalled = 1;
    else if (r.winner.empty()) one.draws = 1;
    for (const auto& e : fight.fighters) {
      FighterTally& t = one.fighters[e.id];
      if (r.winner == e.id) {
        t.wins = 1;
        (r.how == "KO" ? t.koWins : t.timeoutWins) = 1;
        if (const Snapshot* s = r.report.final.find(e.id)) t.healthLeftOnWin = std::max<Int>(s->health, 0);
      }
    }
    // Damage dealt = what the opponent lost (1v1).
    for (const auto& e : fight.fighters) {
      for (const auto& o : fight.fighters) {
        if (o.id == e.id) continue;
        const Snapshot* s0 = r.report.start.find(o.id);
        const Snapshot* s1 = r.report.final.find(o.id);
        if (s0 && s1) one.fighters[e.id].damageDealt += std::max<Int>(s0->health - std::max<Int>(s1->health, 0), 0);
      }
    }
    for (const auto& s : r.steps)
      if (s.actor)
        if (FighterTally* t = one.fighters.find(*s.actor)) t->inputs[s.input] += 1;
    for (const auto& [id, byInput] : r.damage)
      if (FighterTally* t = one.fighters.find(id)) t->damageBy = byInput;
    one.provisional = r.provisional;
    merge(out, one);
  }
  return out;
}

void merge(BatchResult& into, const BatchResult& part) {
  if (part.fights == 0) return;
  if (into.fights == 0) {
    into.framesMin = part.framesMin;
    into.framesMax = part.framesMax;
  } else {
    into.framesMin = std::min(into.framesMin, part.framesMin);
    into.framesMax = std::max(into.framesMax, part.framesMax);
  }
  into.fights += part.fights;
  into.draws += part.draws;
  into.stalled += part.stalled;
  into.framesSum += part.framesSum;
  into.stepsSum += part.stepsSum;
  into.illegalFights += part.illegalFights;
  into.illegalSeeds.insert(into.illegalSeeds.end(), part.illegalSeeds.begin(), part.illegalSeeds.end());
  std::sort(into.illegalSeeds.begin(), into.illegalSeeds.end());
  for (const auto& [id, t] : part.fighters) {
    FighterTally& f = into.fighters[id];
    f.wins += t.wins;
    f.koWins += t.koWins;
    f.timeoutWins += t.timeoutWins;
    f.healthLeftOnWin += t.healthLeftOnWin;
    f.damageDealt += t.damageDealt;
    addMap(f.inputs, t.inputs);
    for (const auto& [k, d] : t.damageBy) {
      MoveDamage& m = f.damageBy[k];
      m.damage += d.damage;
      m.hits += d.hits;
    }
  }
  addMap(into.provisional, part.provisional);
}

}  // namespace ub
