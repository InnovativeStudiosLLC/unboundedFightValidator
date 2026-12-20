// Phase 3: the rule-based policy and the exchange resolver. See ai.hpp.
//
// One exchange = both fighters choose at once, then frames decide. The resolver only uses what each
// fighter could see (HUD snapshot, vulnerable state, their own kit and frame advantage), and writes
// the exchange as ordinary steps that the engine checks.
//
// Timing model (no positions; everyone is in range):
// - An attack lands at its startup plus however many frames its user is minus.
// - The earlier landing wins; the later attack is interrupted. An exact tie is a clash: nothing lands.
// - Block stops strikes, not throws. A parry catches a strike that lands after the parry comes out.
// - A sidestep evades a strike or throw that lands after the sidestep clears its path (each
//   character's burst decides that frame). Every attack is treated as linear.
// - A whiffed attack (evaded, or a parry or empty slot that catches nothing) gives the other fighter a
//   guaranteed punish inside its active + recovery frames. A blocked attack gives one when the
//   blocker's move is no slower than their frame advantage.
#include "unbounded/ai.hpp"

#include <algorithm>

namespace ub {

// ---------- RNG ----------
Rng::Rng(std::uint64_t seed, std::uint64_t stream) {
  inc_ = (stream << 1u) | 1u;
  next();
  state_ += seed;
  next();
}
std::uint32_t Rng::next() {
  const std::uint64_t old = state_;
  state_ = old * 6364136223846793005ULL + inc_;
  const auto xorshifted = static_cast<std::uint32_t>(((old >> 18u) ^ old) >> 27u);
  const auto rot = static_cast<std::uint32_t>(old >> 59u);
  return (xorshifted >> rot) | (xorshifted << ((32u - rot) & 31u));
}
Int Rng::below(Int n) {
  if (n <= 1) return 0;
  const auto bound = static_cast<std::uint32_t>(n);
  const std::uint32_t threshold = (0u - bound) % bound;
  for (;;) {
    const std::uint32_t r = next();
    if (r >= threshold) return static_cast<Int>(r % bound);
  }
}
Int Rng::weighted(const std::vector<Int>& weights) {
  Int total = 0;
  for (Int w : weights) total += std::max<Int>(0, w);
  if (total <= 0) return -1;
  Int pick = below(total);
  for (std::size_t i = 0; i < weights.size(); ++i) {
    const Int w = std::max<Int>(0, weights[i]);
    if (pick < w) return static_cast<Int>(i);
    pick -= w;
  }
  return -1;
}

namespace {

enum class Intent { Attack, Throw, Block, Sidestep, Parry, Walk };
const char* intentKey(Intent i) {
  switch (i) {
    case Intent::Attack: return "attack";
    case Intent::Throw: return "throw";
    case Intent::Block: return "block";
    case Intent::Sidestep: return "sidestep";
    case Intent::Parry: return "parry";
    case Intent::Walk: return "walk";
  }
  return "walk";
}
constexpr Intent kIntents[] = {Intent::Attack, Intent::Throw, Intent::Block, Intent::Sidestep, Intent::Parry, Intent::Walk};

struct Choice {
  Intent intent = Intent::Walk;
  const MoveOption* move = nullptr;  // for attack, throw, parry
};

Int weightOf(const OrderedMap<Int>& m, std::string_view k) {
  const Int* v = m.find(k);
  return v ? *v : 0;
}

class Player {
 public:
  Player(const Fight& fight, const Rules& rules, const OrderedMap<Kit>& kits, const OrderedMap<Profile>& profiles, const PlayOptions& opts)
      : session_(fight, rules, kits), profiles_(profiles), opts_(opts), rng_(opts.seed), rules_(rules) {
    for (const auto& e : fight.fighters) ids_.push_back(e.id);
    for (const auto& [sid, sec] : fight.arena.sections) sections_.push_back(sid);
  }

  PlayResult run() {
    PlayResult out;
    session_.beginRound("Round 1");
    const std::string& a = ids_[0];
    const std::string& b = ids_[1];
    while (true) {
      const FighterView va = session_.view(a), vb = session_.view(b);
      const bool aDown = va.snap.ko || va.bodiless || va.snap.health <= 0;
      const bool bDown = vb.snap.ko || vb.bodiless || vb.snap.health <= 0;
      if (aDown || bDown) {
        out.how = aDown && bDown ? "draw" : "KO";
        out.winner = aDown && bDown ? "" : aDown ? b : a;
        break;
      }
      if (session_.frame() >= opts_.roundFrames) {
        // Time-out: the higher share of health wins (provisional).
        const Int pa = va.snap.health * 1000 / maxHealth(a), pb = vb.snap.health * 1000 / maxHealth(b);
        out.how = pa == pb ? "draw" : "time-out";
        out.winner = pa == pb ? "" : pa > pb ? a : b;
        hit("match.timeout: higher health % wins");
        break;
      }
      if (static_cast<Int>(steps_.size()) >= opts_.maxSteps) {
        out.how = "stalled";
        break;
      }
      exchange(a, b);
    }
    out.frames = session_.frame();
    out.report = session_.finish();
    out.illegal = static_cast<Int>(out.report.errors.size());
    out.steps = std::move(steps_);
    out.provisional = std::move(provisional_);
    return out;
  }

 private:
  Session session_;
  const OrderedMap<Profile>& profiles_;
  PlayOptions opts_;
  Rng rng_;
  const Rules& rules_;
  std::vector<std::string> ids_, sections_;
  std::vector<Step> steps_;
  OrderedMap<Int> provisional_;
  OrderedMap<Int> cracks_;  // our own count per floor section, to spread ground bounces
  // A whiff the other fighter can punish: punisher id and the window.
  std::optional<std::pair<std::string, Int>> whiffPunish_;
  bool advFresh_ = false;  // the last exchange left someone plus or minus
  // Only advantage from a blocked attack or a hit guarantees a punish (the other fighter is still in
  // block- or hitstun). Knockdown advantage is a wake-up mix-up: the riser can block or sidestep.
  bool advGuarantees_ = false;

  void hit(const std::string& key) { provisional_[key] += 1; }
  bool knockedDown() {
    for (const auto& id : ids_) if (session_.view(id).vulnerable == std::optional<std::string>("downed")) return true;
    return false;
  }
  Int maxHealth(const std::string& id) {
    (void)id;
    return 100;
  }
  const Profile* profile(const std::string& id) const { return profiles_.find(id); }

  void emit(Step s) {
    s.n = static_cast<Int>(steps_.size() + 1);
    steps_.push_back(s);
    session_.step(std::move(s));
  }
  Step stepFor(const std::string& actor, const std::string& input, const std::string& target) {
    Step s;
    s.actor = actor;
    s.input = input;
    s.target = target;
    return s;
  }
  // Ground bounces crack the floor. With no positions, each one lands on the least-cracked section.
  void floorFor(Step& s, const MoveOption& m) {
    if (!m.hitState || *m.hitState != "groundBounce" || sections_.empty()) return;
    std::string best = sections_.front();
    for (const auto& id : sections_) if (weightOf(cracks_, id) < weightOf(cracks_, best)) best = id;
    cracks_[best] += 1;
    s.env = Env{best, std::nullopt, std::nullopt};
    hit("ai.floor: no positions, so a ground bounce cracks the least-cracked section");
  }

  // Best damage whose startup fits `window`. Ties: faster, then kit order.
  const MoveOption* bestFitting(const std::vector<MoveOption>& opts, Int window, bool convertible, bool targetAirborne, bool allowThrows) {
    const MoveOption* best = nullptr;
    Int bestScore = -1;
    for (const auto& o : opts) {
      if (o.kind == "parry") continue;
      if (o.kind == "throw" && !allowThrows) continue;
      if (o.airTargetOnly && !targetAirborne) continue;
      if (o.startup > window) continue;
      Int score = o.damage.value_or(0) * 100;
      if (convertible && o.kind != "throw") score = score * rules_.conversionMultiplier.raw / Fixed::kScale;
      if (!best || score > bestScore || (score == bestScore && o.startup < best->startup)) { best = &o; bestScore = score; }
    }
    return best;
  }

  Choice choose(const std::string& me, const std::vector<MoveOption>& opts, Int adv) {
    const Profile* p = profile(me);
    Choice c;
    if (!p) { c.intent = Intent::Block; return c; }
    const OrderedMap<Int>& table = !advFresh_ || adv == 0 ? p->neutral : adv > 0 ? p->plus : p->minus;
    // Drop intents with nothing to back them (no throw or parry in the kit, say).
    std::vector<Int> w;
    for (Intent i : kIntents) {
      Int wi = weightOf(table, intentKey(i));
      if (i == Intent::Attack || i == Intent::Throw || i == Intent::Parry) {
        const std::string kind = i == Intent::Attack ? "strike" : i == Intent::Throw ? "throw" : "parry";
        bool any = false;
        for (const auto& o : opts) if (o.kind == kind && !o.airTargetOnly && weightOf(p->moves, o.input) > 0) any = true;
        if (!any) wi = 0;
      }
      w.push_back(wi);
    }
    const Int pick = rng_.weighted(w);
    c.intent = pick < 0 ? Intent::Block : kIntents[pick];
    if (c.intent == Intent::Attack || c.intent == Intent::Throw || c.intent == Intent::Parry) {
      const std::string kind = c.intent == Intent::Attack ? "strike" : c.intent == Intent::Throw ? "throw" : "parry";
      std::vector<const MoveOption*> cands;
      std::vector<Int> mw;
      for (const auto& o : opts) {
        if (o.kind != kind || o.airTargetOnly) continue;
        const Int wi = weightOf(p->moves, o.input);
        if (wi <= 0) continue;
        cands.push_back(&o);
        mw.push_back(wi);
      }
      const Int m = rng_.weighted(mw);
      if (m < 0) c.intent = Intent::Block;
      else c.move = cands[static_cast<std::size_t>(m)];
    }
    return c;
  }

  // A guaranteed hit: the target can't act in time. Converts when the state allows.
  bool freeHit(const std::string& att, const std::string& def, Int window, const FighterView& dv, const std::string& why) {
    const std::vector<MoveOption> opts = session_.options(att);
    const bool convertible = dv.convertible;
    const MoveOption* m = bestFitting(opts, window, convertible, dv.airborne, !dv.airborne && dv.vulnerable != std::optional<std::string>("launch"));
    if (!m) return false;
    Step s = stepFor(att, m->input, def);
    s.outcome = Outcome::Hit;
    s.conversion = convertible && m->kind != "throw";
    s.note = why;
    floorFor(s, *m);
    emit(std::move(s));
    advFresh_ = true;
    advGuarantees_ = !knockedDown();
    return true;
  }

  Int landing(const MoveOption& m, Int adv) const { return m.startup + std::max<Int>(0, -adv); }

  void exchange(const std::string& a, const std::string& b) {
    const FighterView va = session_.view(a), vb = session_.view(b);

    // 1. Collapse: one knee, can't act or block.
    if (va.halted != vb.halted) {
      const std::string& att = va.halted ? b : a;
      const std::string& def = va.halted ? a : b;
      if (!freeHit(att, def, rules_.clock.haltedFrames, va.halted ? va : vb, "Collapse: can't act or block")) walk(att);
      return;
    }
    if (va.halted && vb.halted) { walk(a); return; }

    // 2. A vulnerable state (launch, crumple, stagger, bounce, splat): a guaranteed follow-up that fits the window.
    for (int i = 0; i < 2; ++i) {
      const FighterView& dv = i == 0 ? va : vb;
      const std::string& def = i == 0 ? a : b;
      const std::string& att = i == 0 ? b : a;
      if (!dv.vulnerable || *dv.vulnerable == "downed") continue;
      const Int window = dv.window.value_or(20);
      if (!freeHit(att, def, window, dv, std::string("follow-up inside the ") + std::to_string(window) + "f " + *dv.vulnerable)) {
        // Nothing fits: the window passes and the victim recovers.
        emit(stepFor(def, "recover", att));
        advFresh_ = false;
      }
      whiffPunish_.reset();
      return;
    }

    // 3. Knocked down: get up (quick-rise when allowed and chosen).
    for (int i = 0; i < 2; ++i) {
      const FighterView& dv = i == 0 ? va : vb;
      const std::string& me = i == 0 ? a : b;
      if (dv.vulnerable != std::optional<std::string>("downed")) continue;
      const Profile* p = profile(me);
      const bool quick = dv.quickRise && rng_.below(100) < (p ? p->quickRiseRate : 100);
      emit(stepFor(me, quick ? "quick-rise" : "rise", i == 0 ? b : a));
      advFresh_ = true;  // the knockdown's advantage still stands, as a mix-up
      advGuarantees_ = false;
      whiffPunish_.reset();
      return;
    }

    // 4. A whiff to punish.
    if (whiffPunish_) {
      const auto [punisher, window] = *whiffPunish_;
      whiffPunish_.reset();
      const std::string& victim = punisher == a ? b : a;
      const Profile* p = profile(punisher);
      if (rng_.below(100) < (p ? p->punishRate : 100) && freeHit(punisher, victim, window, session_.view(victim), "whiff punish")) return;
    }

    // 5. Frame advantage that guarantees a punish (blocked, or hit by a slow-recovering move).
    const Int advA = session_.advOn(a, b), advB = session_.advOn(b, a);
    const std::vector<MoveOption> oa = session_.options(a), ob = session_.options(b);
    if (advFresh_ && advGuarantees_) {
      for (int i = 0; i < 2; ++i) {
        const std::string& me = i == 0 ? a : b;
        const std::string& them = i == 0 ? b : a;
        const Int adv = i == 0 ? advA : advB;
        if (adv <= 0) continue;
        const MoveOption* m = bestFitting(i == 0 ? oa : ob, adv, false, false, true);
        const Profile* p = profile(me);
        if (m && rng_.below(100) < (p ? p->punishRate : 100)) {
          freeHit(me, them, adv, i == 0 ? vb : va, "punish at +" + std::to_string(adv));
          return;
        }
      }
    }

    // 6. Simultaneous choice.
    const Choice ca = choose(a, oa, advFresh_ ? advA : 0);
    const Choice cb = choose(b, ob, advFresh_ ? advB : 0);
    resolve(a, ca, advFresh_ ? advA : 0, va, b, cb, advFresh_ ? advB : 0, vb);
  }

  void walk(const std::string& me) {
    Step s;
    s.actor = me;
    s.input = "walk in";
    emit(std::move(s));
    advFresh_ = false;
  }

  static bool attacks(const Choice& c) { return c.move && (c.intent == Intent::Attack || c.intent == Intent::Throw); }

  void resolve(const std::string& a, const Choice& ca, Int advA, const FighterView& va, const std::string& b, const Choice& cb, Int advB,
               const FighterView& vb) {
    const bool atkA = attacks(ca), atkB = attacks(cb);
    const bool parA = ca.intent == Intent::Parry && ca.move, parB = cb.intent == Intent::Parry && cb.move;

    // Neither commits: a neutral beat.
    if (!atkA && !atkB && !parA && !parB) {
      if (ca.intent == Intent::Sidestep || cb.intent == Intent::Sidestep) {
        emit(stepFor(ca.intent == Intent::Sidestep ? a : b, "sidestep", ca.intent == Intent::Sidestep ? b : a));
      } else {
        walk(ca.intent == Intent::Walk || cb.intent != Intent::Walk ? a : b);
      }
      advFresh_ = false;
      return;
    }
    // Both parry: both whiff; nobody punishes in time.
    if (parA && parB) {
      whiffs(a, ca, b, false);
      whiffs(b, cb, a, false);
      advFresh_ = false;
      return;
    }

    // Attack (or parry) against attack (or parry).
    if ((atkA || parA) && (atkB || parB)) {
      const Int la = landing(*ca.move, advA), lb = landing(*cb.move, advB);
      // A parry only catches a strike; against a throw it whiffs and the throw lands.
      if (parA && cb.move->kind == "throw") { whiffs(a, ca, b, false); land(b, cb, a, false); return; }
      if (parB && ca.move->kind == "throw") { whiffs(b, cb, a, false); land(a, ca, b, false); return; }
      if (la == lb) {
        // A clash: trades are undefined, so nothing lands.
        hit("ai.trade: simultaneous landings are undefined; treated as a clash, nothing lands");
        walk(a);
        return;
      }
      const bool aWins = la < lb;
      const std::string& w = aWins ? a : b;
      const std::string& l = aWins ? b : a;
      const Choice& cw = aWins ? ca : cb;
      const Choice& cl = aWins ? cb : ca;
      Step slow = stepFor(l, cl.move->input, w);  // pending, then interrupted
      emit(std::move(slow));
      Step fast = stepFor(w, cw.move->input, l);
      fast.interrupts = true;
      fast.outcome = Outcome::Hit;
      fast.note = cw.move->kind == "parry" ? "parries" : "lands first";
      floorFor(fast, *cw.move);
      emit(std::move(fast));
      advFresh_ = true;
      advGuarantees_ = !knockedDown();
      return;
    }

    // One side commits; the other defends or moves.
    const bool aCommits = atkA || parA;
    const std::string& att = aCommits ? a : b;
    const std::string& def = aCommits ? b : a;
    const Choice& catt = aCommits ? ca : cb;
    const Choice& cdef = aCommits ? cb : ca;
    const Int attAdv = aCommits ? advA : advB, defAdv = aCommits ? advB : advA;
    const FighterView& dv = aCommits ? vb : va;

    if (catt.intent == Intent::Parry) {  // a parry with nothing to catch
      if (cdef.intent == Intent::Sidestep) emit(stepFor(def, "sidestep", att));
      whiffs(att, catt, def, true);
      return;
    }
    const MoveOption& m = *catt.move;
    if (cdef.intent == Intent::Sidestep) {
      emit(stepFor(def, "sidestep", att));
      const Int evadeAt = std::max<Int>(0, -defAdv) + dv.sidestepEvade;
      hit("ai.sidestep: every attack is linear; a sidestep evades one that lands after the burst clears its path");
      if (landing(m, attAdv) > evadeAt) whiffs(att, catt, def, true);
      else land(att, catt, def, false);
      return;
    }
    if (cdef.intent == Intent::Block && m.kind == "strike") {
      const Profile* p = profile(def);
      const bool pg = !dv.snap.conditions.empty() && std::find(dv.snap.conditions.begin(), dv.snap.conditions.end(), "Shame") != dv.snap.conditions.end()
                          ? false
                          : rng_.below(100) < (p ? p->perfectGuardRate : 0);
      Step s = stepFor(att, m.input, def);
      s.outcome = pg ? Outcome::PerfectGuard : Outcome::Block;
      emit(std::move(s));
      advFresh_ = true;
      advGuarantees_ = true;
      return;
    }
    // Throw into block, or anything into a walk: it lands.
    land(att, catt, def, false);
  }

  void land(const std::string& att, const Choice& c, const std::string& def, bool conversion) {
    Step s = stepFor(att, c.move->input, def);
    s.outcome = Outcome::Hit;
    s.conversion = conversion;
    floorFor(s, *c.move);
    emit(std::move(s));
    advFresh_ = true;
    advGuarantees_ = !knockedDown();
  }
  void whiffs(const std::string& att, const Choice& c, const std::string& def, bool punishable) {
    Step s = stepFor(att, c.move->input, def);
    if (c.move->kind == "parry") {
      // A parry that catches nothing: the engine has it pending until something resolves it.
      s.outcome = Outcome::Whiff;
    } else {
      s.outcome = Outcome::Whiff;
    }
    emit(std::move(s));
    advFresh_ = false;
    if (punishable) whiffPunish_ = std::make_pair(def, c.move->whiffRecovery);
  }
};

}  // namespace

PlayResult play(const Fight& fight, const Rules& rules, const OrderedMap<Kit>& kits, const OrderedMap<Profile>& profiles, const PlayOptions& opts) {
  if (fight.fighters.size() != 2) {
    PlayResult r;
    r.how = "unsupported: play() is 1v1 for now";
    return r;
  }
  Fight f = fight;
  f.rounds.clear();
  return Player(f, rules, kits, profiles, opts).run();
}

}  // namespace ub
