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

#include <array>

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

enum class Intent { Attack, Throw, Block, Sidestep, Parry, Walk, Backdash, Stance, Teleport };
const char* intentKey(Intent i) {
  switch (i) {
    case Intent::Attack: return "attack";
    case Intent::Throw: return "throw";
    case Intent::Block: return "block";
    case Intent::Sidestep: return "sidestep";
    case Intent::Parry: return "parry";
    case Intent::Walk: return "walk";
    case Intent::Backdash: return "backdash";
    case Intent::Stance: return "stance";
    case Intent::Teleport: return "teleport";
  }
  return "walk";
}
constexpr Intent kIntents[] = {Intent::Attack, Intent::Throw, Intent::Block, Intent::Sidestep, Intent::Parry, Intent::Walk, Intent::Backdash, Intent::Stance, Intent::Teleport};
constexpr std::size_t kIntentCount = 9;

// Reads (Phase 4, provisional): what my intent (row) is worth against theirs (column), from the
// exchange resolver's rules. +2 wins the exchange outright (a hit, a whiff punish), +1 gains a little
// (advantage, a free approach), 0 nothing, −1 and −2 the reverse. A guarding stance scores as a
// block. Columns in kIntents order: attack, throw, block, sidestep, parry, walk, backdash, stance, teleport.
constexpr int kPayoff[kIntentCount][kIntentCount] = {
    /* attack   */ {0, 1, -2, -1, -2, 2, -1, -2, -2},
    /* throw    */ {-1, 0, 2, -1, 2, 2, -1, 2, -2},
    /* block    */ {1, -2, 0, 0, 1, 0, 0, 0, 1},
    /* sidestep */ {2, 1, 0, 0, 1, 0, 0, 0, 0},
    /* parry    */ {2, -2, -1, -1, 0, -1, -1, -1, -1},
    /* walk     */ {-2, -2, 0, 0, 1, 0, 1, 0, 1},
    /* backdash */ {1, 1, 0, 0, 1, -1, 0, 0, 0},
    /* stance   */ {1, -2, 0, 0, 1, 0, 0, 0, 1},
    /* teleport */ {2, 2, -1, 0, 1, -1, 0, -1, 0},
};
std::size_t intentIndex(Intent i) {
  for (std::size_t k = 0; k < kIntentCount; ++k) if (kIntents[k] == i) return k;
  return 0;
}
const char* kOki[] = {"stayDown", "backRoll", "sideRoll", "rise", "quickRise"};
const char* kOkiTokens[] = {"stay down", "back roll", "side roll", "rise", "quick-rise"};
const char* kOkiAttack[] = {"groundHit", "meaty", "throw", "wait"};

struct Choice {
  Intent intent = Intent::Walk;
  const MoveOption* move = nullptr;  // for attack, throw, parry
  std::optional<MoveOption> stance;  // for stance: the entry
  std::optional<TeleportOption> teleport;
};

Int weightOf(const OrderedMap<Int>& m, std::string_view k) {
  const Int* v = m.find(k);
  return v ? *v : 0;
}

// A move's weight for a profile: its own entry if `moves` names it, else the sum of its roles.
Int moveWeight(const Profile& p, const MoveOption& o) {
  if (const Int* v = p.moves.find(o.input)) return *v;
  Int w = 0;
  for (const auto& r : o.roles) w += weightOf(p.roles, r);
  return w;
}

class Player {
 public:
  Player(const Fight& fight, const Rules& rules, const OrderedMap<Kit>& kits, const OrderedMap<Profile>& profiles, const PlayOptions& opts)
      : session_(fight, rules, kits, RunOptions{false, true, opts.ledger}), profiles_(profiles), kits_(kits), opts_(opts), rng_(opts.seed), rules_(rules) {
    for (const auto& e : fight.fighters) ids_.push_back(e.id);
    for (const auto& [sid, sec] : fight.arena.sections) sections_.push_back(sid);
  }

  PlayResult run() {
    PlayResult out;
    session_.beginRound("Round 1");
    const std::string& a = ids_[0];
    const std::string& b = ids_[1];
    while (true) {
      session_.settle();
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
    out.damage = std::move(damage_);
    return out;
  }

 private:
  enum class StaggerPress { None, Mash, Block };
  StaggerPress staggerPress_ = StaggerPress::None;
  Int mashFree_ = 0, grabExtra_ = 0;  // the frame a masher is free, and how much later a grab still lands on them
  bool overpress_ = false;
  Session session_;
  const OrderedMap<Profile>& profiles_;
  const OrderedMap<Kit>& kits_;
  PlayOptions opts_;
  Rng rng_;
  const Rules& rules_;
  std::vector<std::string> ids_, sections_;
  std::vector<Step> steps_;
  OrderedMap<Int> provisional_;
  OrderedMap<OrderedMap<MoveDamage>> damage_;
  // fighter → situation (neutral, plus, minus) → how often they chose each intent.
  OrderedMap<std::array<std::array<Int, kIntentCount>, 4>> seen_;
  OrderedMap<Int> cracks_;  // our own count per floor section, to spread ground bounces
  // A whiff the other fighter can punish: punisher id and the window.
  std::optional<std::pair<std::string, Int>> whiffPunish_;
  bool advFresh_ = false;  // the last exchange left someone plus or minus
  // Only advantage from a blocked attack or a hit guarantees a punish (the other fighter is still in
  // block- or hitstun). Knockdown advantage is oki: a two-sided guess.
  bool advGuarantees_ = false;
  bool stayedDown_ = false;  // a fighter may stay down once per knockdown

  void hit(const std::string& key) { provisional_[key] += 1; }
  Int maxHealth(const std::string& id) {
    const Kit* k = kits_.find(id);
    return k && k->healthMax > 0 ? k->healthMax : 100;
  }
  const Profile* profile(const std::string& id) const { return profiles_.find(id); }
  bool inGuardingStance(const std::string& id) {
    const Kit* k = kits_.find(id);
    if (!k) return false;
    for (const auto& sid : session_.view(id).snap.inStates)
      if (const KitState* st = k->states.find(sid); st && st->guarding) return true;
    return false;
  }
  void enterStance(const std::string& me, const Choice& c, const std::string& them) {
    // A season turning sets off the seeds underfoot. Someone free to move steps off them if they can see
    // the turn and be clear before the fuse burns down.
    if (c.stance->kind == "state:turnSeason") {
      const FighterView tv = session_.view(them);
      const Profile* p = profile(them);
      if (tv.seedsUnderfoot > 0 && tv.stepOff) {
        const Int react = p ? p->reactionFrames + rng_.below(std::max<Int>(1, p->reactionSpread)) : 12;
        if (react + tv.stepOff->second <= c.stance->startup + session_.view(me).seedFuse) {
          hit("ai.seeds: a fighter who can react in time steps off a seed before it bursts");
          move(them, tv.stepOff->first, me);
        }
      }
    }
    hit("ai.stance: entering a stance takes its startup; a strike landing first hits, later it meets the stance");
    move(me, c.stance->input, them);
  }
  Int gap(const std::string& a, const std::string& b) { return session_.gap(a, b); }
  bool inReach(const MoveOption& m, const std::string& att, const std::string& def) { return gap(att, def) <= m.reach || gap(att, def) == 0; }

  void emit(Step s) {
    if (s.actor && s.input != "—" && gone(*s.actor)) return;  // a seed or Wither took them down first
    if (rules_.presses && s.outcome == Outcome::Hit && s.target && !s.mash)
      if (const Profile* p = profile(*s.target)) s.hitPress = rng_.below(100) < p->timedPressRate;
    s.n = static_cast<Int>(steps_.size() + 1);
    steps_.push_back(s);
    Int before[2];
    for (std::size_t i = 0; i < 2; ++i) before[i] = std::max<Int>(session_.view(ids_[i]).snap.health, 0);
    const std::string actor = s.actor.value_or(""), input = s.input;
    session_.step(std::move(s));
    for (std::size_t i = 0; i < 2; ++i) {
      const Int lost = before[i] - std::max<Int>(session_.view(ids_[i]).snap.health, 0);
      if (lost <= 0) continue;
      const std::string& by = ids_[1 - i];
      MoveDamage& d = damage_[by][actor == by ? input : std::string("(own step)")];
      d.damage += lost;
      d.hits += 1;
    }
  }
  Step stepFor(const std::string& actor, const std::string& input, const std::string& target) {
    Step s;
    s.actor = actor;
    s.input = input;
    s.target = target;
    return s;
  }
  void move(const std::string& me, const std::string& token, const std::string& them) {
    emit(stepFor(me, token, them));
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

  // Best damage whose startup fits `window` and that reaches (`gapAfter`). Ties: faster, then kit order.
  const MoveOption* bestFitting(const std::vector<MoveOption>& opts, Int window, bool convertible, bool targetAirborne, bool allowThrows, Int gapAfter,
                                bool grounded = false) {
    const MoveOption* best = nullptr;
    Int bestScore = -1;
    for (const auto& o : opts) {
      if (o.kind == "parry") continue;
      if (o.kind == "throw" && !allowThrows) continue;
      if (o.airTargetOnly && !targetAirborne) continue;
      if (grounded && !o.hitsGrounded) continue;
      if (!grounded && o.downedOnly) continue;
      if (o.startup > (o.kind == "throw" ? window + grabExtra_ : window)) continue;
      if (gapAfter > 0 && gapAfter > o.reach) continue;
      Int score = o.damage.value_or(0) * 100;
      if (convertible && o.kind != "throw") score = score * rules_.conversionMultiplier.raw / Fixed::kScale;
      if (!best || score > bestScore || (score == bestScore && o.startup < best->startup)) { best = &o; bestScore = score; }
    }
    return best;
  }

  // The longest strike a fighter would actually use.
  Int threat(const std::vector<MoveOption>& opts, const Profile& p) const {
    Int far = 0;
    for (const auto& o : opts) if (o.kind == "strike" && !o.airTargetOnly && !o.downedOnly && moveWeight(p, o) > 0) far = std::max(far, o.reach);
    return far;
  }
  const OrderedMap<Int>& neutralTable(const std::string& me, const std::string& them, const Profile& p, const std::vector<MoveOption>& opts) {
    if (p.outranged.empty() && p.outranging.empty()) return p.neutral;
    const Profile* o = profile(them);
    const Int g = gap(me, them), mine = threat(opts, p), theirs = o ? threat(session_.options(them), *o) : 0;
    if (g > mine && g <= theirs && !p.outranged.empty()) return p.outranged;
    if (g <= mine && g > theirs && !p.outranging.empty()) return p.outranging;
    return p.neutral;
  }

  Choice choose(const std::string& me, const std::string& them, const std::vector<MoveOption>& opts, Int adv) {
    const Profile* p = profile(me);
    Choice c;
    if (!p) { c.intent = Intent::Block; return c; }
    const bool held = inGuardingStance(me);
    const FighterView mv = session_.view(me);
    const bool cornered = mv.room && *mv.room < rules_.movementBaseline.clearance;  // no floor left to back into
    // neutral, plus, minus, or in a guarding stance (its own table)
    const int situation = held && !p->inStance.empty() ? 3 : !advFresh_ || adv == 0 ? 0 : adv > 0 ? 1 : 2;
    const OrderedMap<Int>& table = situation == 3 ? p->inStance : situation == 0 ? neutralTable(me, them, *p, opts) : situation == 1 ? p->plus : p->minus;
    const std::vector<MoveOption> stances = session_.stances(me);
    const std::vector<TeleportOption> ports = session_.teleports(me);
    std::vector<Int> w;
    for (Intent i : kIntents) {
      Int wi = weightOf(table, intentKey(i));
      if (i == Intent::Stance && stances.empty()) wi = 0;
      if (i == Intent::Teleport && ports.empty()) wi = 0;
      if (i == Intent::Backdash && cornered) wi = 0;
      if (i == Intent::Attack || i == Intent::Throw || i == Intent::Parry) {
        const std::string kind = i == Intent::Attack ? "strike" : i == Intent::Throw ? "throw" : "parry";
        bool any = false;
        for (const auto& o : opts) if (o.kind == kind && !o.airTargetOnly && moveWeight(*p, o) > 0) any = true;
        if (!any) wi = 0;
      }
      w.push_back(wi);
    }
    // My plus is their minus: read what they chose in the mirror situation (not from inside a stance).
    const int theirs = situation == 0 ? 0 : 3 - situation;
    if (p->adapt > 0 && situation < 3) w = read(w, seen_[them][static_cast<std::size_t>(theirs)], *p);
    const Int pick = rng_.weighted(w);
    c.intent = pick < 0 ? Intent::Block : kIntents[pick];
    if (c.intent == Intent::Stance) c.stance = stances[static_cast<std::size_t>(rng_.below(static_cast<Int>(stances.size())))];
    if (c.intent == Intent::Teleport) {
      std::vector<Int> tw;
      for (const auto& t : ports) tw.push_back(weightOf(p->moves, t.input));
      const Int t = rng_.weighted(tw);
      c.teleport = ports[t < 0 ? 0 : static_cast<std::size_t>(t)];
    }
    if (c.intent == Intent::Attack || c.intent == Intent::Throw || c.intent == Intent::Parry) {
      const std::string kind = c.intent == Intent::Attack ? "strike" : c.intent == Intent::Throw ? "throw" : "parry";
      std::vector<const MoveOption*> cands;
      std::vector<Int> mw;
      for (const auto& o : opts) {
        if (o.kind != kind || o.airTargetOnly || o.downedOnly) continue;
        if (kind != "parry" && !inReach(o, me, them)) continue;  // a player picks what reaches
        const Int wi = moveWeight(*p, o);
        if (wi <= 0) continue;
        cands.push_back(&o);
        mw.push_back(wi);
      }
      const Int m = rng_.weighted(mw);
      if (m >= 0) c.move = cands[static_cast<std::size_t>(m)];
      else c.intent = c.intent == Intent::Parry ? Intent::Block : Intent::Walk;  // nothing reaches: close the gap
    }
    seen_[me][static_cast<std::size_t>(situation)][intentIndex(c.intent)] += 1;
    return c;
  }

  // Reads: blends the profile's weights with a counter to the opponent's observed choices. Each of
  // my intents scores its expected payoff against their mix; those above the average get the
  // counter's share, in proportion. Integers only; weights are scaled to 1000 first.
  std::vector<Int> read(const std::vector<Int>& w, const std::array<Int, kIntentCount>& theirs, const Profile& p) {
    Int seen = 0, total = 0;
    for (Int n : theirs) seen += n;
    for (Int x : w) total += x;
    if (seen == 0 || total <= 0) return w;
    std::vector<Int> ev(kIntentCount, 0);
    Int sum = 0, avail = 0;
    for (std::size_t i = 0; i < kIntentCount; ++i) {
      if (w[i] <= 0) continue;
      for (std::size_t j = 0; j < kIntentCount; ++j) ev[i] += kPayoff[i][j] * theirs[j];
      sum += ev[i];
      ++avail;
    }
    std::vector<Int> counter(kIntentCount, 0);
    Int ctotal = 0;
    for (std::size_t i = 0; i < kIntentCount; ++i) {
      if (w[i] <= 0) continue;
      counter[i] = std::max<Int>(0, ev[i] * avail - sum);  // above the average, scaled by avail
      ctotal += counter[i];
    }
    if (ctotal == 0) return w;  // nothing beats the average: keep the profile
    hit("ai.read: intent mix moves toward the counter to the opponent's observed choices (payoffs are a guess)");
    const Int conf = std::min(seen, p.readAfter);
    const Int share = p.adapt * conf;               // out of 100 × readAfter
    const Int keep = 100 * p.readAfter - share;
    std::vector<Int> out(kIntentCount, 0);
    for (std::size_t i = 0; i < kIntentCount; ++i) out[i] = keep * (w[i] * 1000 / total) + share * (counter[i] * 1000 / ctotal);
    return out;
  }

  // A guaranteed hit: the target can't act in time. Converts when the state allows. Out of reach,
  // it tries a dash first ("dash, X"), if the dash cancel and the startup still fit the window.
  bool freeHit(const std::string& att, const std::string& def, Int window, const FighterView& dv, const std::string& why, bool grounded = false) {
    const std::vector<MoveOption> opts = session_.options(att);
    const bool convertible = dv.convertible;
    const bool throwsOk = !grounded && !dv.airborne && dv.vulnerable != std::optional<std::string>("launch");
    const Int g = gap(att, def);
    std::string prefix;
    const MoveOption* m = bestFitting(opts, window, convertible, dv.airborne, throwsOk, g, grounded);
    if (!m && g > 0) {
      const FighterView av = session_.view(att);
      const Int after = std::max<Int>(g - av.forwardDash, 2 * rules_.movementBaseline.bodyRadius);
      const Int cancel = 0;  // all movement cancels at any frame (Jacob, 2026-12-19)
      // The dash's own Exhaustion can tip the attacker into Spent, which slows the attack that follows.
      const Int tired = stageStartup(av.snap.exhaustion + rules_.exhaustion.dash) - stageStartup(av.snap.exhaustion);
      m = bestFitting(opts, window - cancel - tired, convertible, dv.airborne, throwsOk, after, grounded);
      if (m) prefix = "dash, ";
      // Still out of reach: teleport in. The target is stuck, so it arrives on a read.
      if (!m && !grounded)
        for (const auto& t : session_.teleports(att)) {
          if (!t.tp.behindWithin) continue;
          m = bestFitting(opts, window - t.startup - t.tp.gone - t.tp.arrivalRead, convertible, dv.airborne, throwsOk,
                          t.gapAfter(g, 2 * rules_.movementBaseline.bodyRadius));
          if (m) { prefix = t.input + ", "; break; }
        }
    }
    if (!m) return false;
    Step s = stepFor(att, prefix + m->input, def);
    s.outcome = Outcome::Hit;
    s.conversion = convertible && m->kind != "throw";
    s.note = why;
    // A punish throw can still be broken (Tekken). On a stagger or Collapse it can't: that grab is guaranteed.
    if (m->kind == "throw" && !dv.vulnerable && !dv.halted) { throwLands(att, *m, def, s); return true; }
    if (dv.vulnerable == std::optional<std::string>("stagger")) {
      if (staggerPress_ == StaggerPress::Mash) {
        const Profile* p = profile(def);
        // Presses up to the frame they recover, or the frame the attack lands if that's sooner.
        s.mash = std::min(m->startup, mashFree_) / (p ? p->mashGap : 1);
        if (overpress_) { s.overpress = true; s.counterHit = m->kind == "strike"; }
        else if (m->kind == "throw" && m->startup > window) {  // out in time to break it
          staggerPress_ = StaggerPress::None;
          grabExtra_ = 0;
          throwLands(att, *m, def, s);
          return true;
        }
      }
      if (staggerPress_ == StaggerPress::Block && m->kind == "strike") { s.outcome = Outcome::Block; s.timedBlock = true; }
      staggerPress_ = StaggerPress::None;
    }
    if (s.outcome == Outcome::Hit) floorFor(s, *m);
    emit(std::move(s));
    advFresh_ = true;
    advGuarantees_ = !knockedDown();
    return true;
  }

  Int stageStartup(Int exhaustion) const {
    Int extra = 0;
    for (const Stage& st : rules_.exhaustion.stages) if (exhaustion >= st.min) extra = st.startup.value_or(0);
    return extra;
  }
  Int landing(const MoveOption& m, Int adv) const { return m.startup + std::max<Int>(0, -adv); }
  bool knockedDown() {
    for (const auto& id : ids_) if (session_.view(id).vulnerable == std::optional<std::string>("downed")) return true;
    return false;
  }

  void exchange(const std::string& a, const std::string& b) {
    const FighterView va = session_.view(a), vb = session_.view(b);

    // 1. Collapse: one knee, can't act or block.
    if (va.halted != vb.halted) {
      const std::string& att = va.halted ? b : a;
      const std::string& def = va.halted ? a : b;
      const FighterView& hv = va.halted ? va : vb;
      const bool downed = hv.vulnerable == std::optional<std::string>("downed");  // knocked down in Collapse: only ground hits reach
      if (!freeHit(att, def, rules_.clock.haltedFrames, hv, "Collapse: can't act or block", downed)) approach(att, def);
      return;
    }
    if (va.halted && vb.halted) {  // both on one knee: nobody can act until it passes
      Step w = stepFor(a, "—", b);
      w.target.reset();
      w.wait = 10;
      emit(std::move(w));
      advFresh_ = false;
      return;
    }

    // 2. A vulnerable state (launch, crumple, stagger, bounce, splat): a guaranteed follow-up that fits the window.
    for (int i = 0; i < 2; ++i) {
      const FighterView& dv = i == 0 ? va : vb;
      const std::string& def = i == 0 ? a : b;
      const std::string& att = i == 0 ? b : a;
      if (!dv.vulnerable || *dv.vulnerable == "downed") continue;
      Int window = dv.window.value_or(20);
      staggerPress_ = StaggerPress::None;
      grabExtra_ = 0;
      if (rules_.presses && *dv.vulnerable == "stagger") {
        // They go for the frame-perfect block, or mash. Mashing leaves the longest startup that still lands.
        const Profile* p = profile(def);
        if (p && rng_.below(100) < p->timedPressRate) staggerPress_ = StaggerPress::Block;
        else if (p && rng_.below(100) < p->mashRate) {
          staggerPress_ = StaggerPress::Mash;
          const Int full = window;
          Int at = 1;  // the frame their presses have eaten the rest of the stagger
          while (at < full - at / p->mashGap * rules_.presses->mashFrames) ++at;
          const Int free = full - at / p->mashGap * rules_.presses->mashFrames;
          mashFree_ = at;
          overpress_ = rng_.below(100) < p->overpressRate;
          // A grab still lands on someone who's out but has no time to move or hit first.
          if (!overpress_) { window = free; grabExtra_ = std::min(full, free + dv.grabEscape - 1) - free; }
          hit("ai.stagger: mashing shortens the window a follow-up has to fit");
        }
      }
      if (!freeHit(att, def, window, dv, std::string("follow-up inside the ") + std::to_string(window) + "f " + *dv.vulnerable)) {
        emit(stepFor(def, "recover", att));  // nothing fits: the window passes
        advFresh_ = false;
      }
      grabExtra_ = 0;
      whiffPunish_.reset();
      return;
    }

    // 3. Knocked down: oki.
    for (int i = 0; i < 2; ++i) {
      const FighterView& dv = i == 0 ? va : vb;
      if (dv.vulnerable != std::optional<std::string>("downed")) continue;
      oki(i == 0 ? b : a, i == 0 ? a : b, dv);
      whiffPunish_.reset();
      return;
    }
    stayedDown_ = false;

    // 4. A whiff to punish.
    if (whiffPunish_) {
      const auto [punisher, window] = *whiffPunish_;
      whiffPunish_.reset();
      const std::string& victim = punisher == a ? b : a;
      const Profile* p = profile(punisher);
      if (rng_.below(100) < (p ? p->punishRate : 100) && freeHit(punisher, victim, window, session_.view(victim), "whiff punish")) return;
      if (p && p->reactRate > 0) {  // too far to punish: take the ground instead
        const Int g = gap(punisher, victim), dash = session_.view(punisher).forwardDash;
        if (g - dash >= 2 * rules_.movementBaseline.bodyRadius) {
          hit("ai.close: a whiff too far away to punish is a free dash in");
          approach(punisher, victim);
          return;
        }
      }
    }

    // 5. Block or hit advantage that guarantees a punish.
    const Int advA = session_.advOn(a, b), advB = session_.advOn(b, a);
    const std::vector<MoveOption> oa = session_.options(a), ob = session_.options(b);
    if (advFresh_ && advGuarantees_) {
      for (int i = 0; i < 2; ++i) {
        const std::string& me = i == 0 ? a : b;
        const std::string& them = i == 0 ? b : a;
        const Int adv = i == 0 ? advA : advB;
        if (adv <= 0) continue;
        const MoveOption* m = bestFitting(i == 0 ? oa : ob, adv, false, false, true, gap(me, them));
        const Profile* p = profile(me);
        if (m && rng_.below(100) < (p ? p->punishRate : 100)) {
          freeHit(me, them, adv, i == 0 ? vb : va, "punish at +" + std::to_string(adv));
          return;
        }
      }
    }

    // 6. Simultaneous choice.
    const Choice ca = choose(a, b, oa, advFresh_ ? advA : 0);
    const Choice cb = choose(b, a, ob, advFresh_ ? advB : 0);
    resolve(a, ca, advFresh_ ? advA : 0, va, b, cb, advFresh_ ? advB : 0, vb);
  }

  // Closing the gap: a dash when it's far, a walk when it's near.
  void approach(const std::string& me, const std::string& them) {
    const FighterView v = session_.view(me);
    const Int g = gap(me, them);
    move(me, g > 0 && g - v.forwardDash >= 2 * rules_.movementBaseline.bodyRadius ? "dash" : "walk in", them);
    advFresh_ = session_.advOn(me, them) != 0;  // a dash can leave some of a big advantage (−20 on block)
    advGuarantees_ = false;
  }

  // ---------- oki (Tekken) ----------
  // The downed fighter picks a wake-up; the attacker picks pressure, at once.
  //   stay down  — beats meaty and throw; loses to a ground hit
  //   back roll  — opens the gap; anything that still reaches is blocked (throws still land)
  //   side roll  — every attack is linear, so everything whiffs
  //   rise / quick-rise — up and guarding: strikes are blocked, a throw lands (breakable)
  void oki(const std::string& att, const std::string& def, const FighterView& dv) {
    if (dv.pinned) {
      // Pinned by a body seed: turn the season while it's in them, so it bursts as thorns (never left to bloom).
      if (session_.view(att).canTurn) { hit("ai.pin: a pinned fighter's seed is turned to thorns"); move(att, "R1", def); }
      else { Step w = stepFor(def, "—", att); w.target.reset(); w.wait = 10; emit(std::move(w)); }
      advFresh_ = false;
      return;
    }
    hit("ai.oki: Tekken-style wake-up guess (stay down, rolls, rise) against ground hit, meaty, throw or wait");
    const Profile* pd = profile(def);
    const Profile* pa = profile(att);
    std::vector<Int> wd;
    for (int i = 0; i < 5; ++i) {
      Int w = pd ? weightOf(pd->oki, kOki[i]) : 0;
      if (i == 0 && stayedDown_) w = 0;
      if (i == 4 && !dv.quickRise) w = 0;
      wd.push_back(w);
    }
    Int d = rng_.weighted(wd);
    if (d < 0) d = 3;  // rise
    const std::vector<MoveOption> opts = session_.options(att);
    const Int g = gap(att, def);
    const MoveOption* ground = bestFitting(opts, 99, false, false, false, g, true);
    const MoveOption* meaty = nullptr;
    const MoveOption* thr = nullptr;
    for (const auto& o : opts) {
      if (o.downedOnly) continue;
      if (o.kind == "strike" && !o.airTargetOnly && g <= o.reach && (!meaty || o.damage.value_or(0) > meaty->damage.value_or(0))) meaty = &o;
      if (o.kind == "throw" && g <= o.reach && (!thr || o.damage.value_or(0) > thr->damage.value_or(0))) thr = &o;
    }
    std::vector<Int> wa;
    for (int i = 0; i < 4; ++i) {
      Int w = pa ? weightOf(pa->okiAttack, kOkiAttack[i]) : 0;
      if ((i == 0 && !ground) || (i == 1 && !meaty) || (i == 2 && !thr)) w = 0;
      wa.push_back(w);
    }
    Int at = rng_.weighted(wa);
    if (at < 0) at = 3;  // wait

    stayedDown_ = d == 0;
    move(def, kOkiTokens[d], att);
    if (at == 3) {  // wait: walk up
      if (d != 0) approach(att, def);
      advFresh_ = true;
      advGuarantees_ = false;
      return;
    }
    const MoveOption& m = at == 0 ? *ground : at == 1 ? *meaty : *thr;
    Step s = stepFor(att, m.input, def);
    const bool reaches = inReach(m, att, def);
    if (d == 0) s.outcome = at == 0 && reaches ? Outcome::Hit : Outcome::Whiff;           // stayed down
    else if (d == 2 || !reaches) s.outcome = Outcome::Whiff;                               // side roll, or rolled out of reach
    else if (m.kind == "throw") { throwLands(att, m, def, s); return; }                    // up: a throw lands, breakable
    else s.outcome = Outcome::Block;                                                       // up and guarding
    const bool whiffed = s.outcome == Outcome::Whiff;
    floorFor(s, m);
    emit(std::move(s));
    advFresh_ = !whiffed;
    advGuarantees_ = !whiffed;
    if (whiffed) whiffPunish_ = std::make_pair(def, m.whiffRecovery);
  }

  void walkIn(const std::string& me, const std::string& them) {
    move(me, "walk in", them);
    advFresh_ = false;
  }

  // Fleet Revision against whatever the other fighter chose at the same moment.
  void teleports(const std::string& me, const TeleportOption& t, Int adv, const std::string& them, const Choice& c, Int theirAdv) {
    const Int offset = std::max<Int>(0, -adv), from = offset + t.startup, gone = from + t.tp.gone;
    const bool parry = c.intent == Intent::Parry && c.move;
    if (attacks(c)) {
      const MoveOption& m = *c.move;
      const Int lands = landing(m, theirAdv);
      const bool reaches = inReach(m, them, me);
      const Profile* p = profile(me);
      const Int react = p ? p->reactionFrames + rng_.below(std::max<Int>(1, p->reactionSpread)) : 12;
      const bool timed = lands >= from + react && reaches;  // slow enough to see coming, as for parries
      if (reaches && ((lands <= from && !timed) || (m.tracks && lands > gone))) {
        hit("ai.teleport: a strike landing in the startup catches it");
        Step s = stepFor(them, m.input, me);
        s.note = "catches the teleport's startup";
        if (m.kind == "throw") { throwLands(them, m, me, s); return; }
        s.outcome = Outcome::Hit;
        floorFor(s, m);
        emit(std::move(s));
        advFresh_ = true;
        advGuarantees_ = !knockedDown();
        return;
      }
      hit(timed ? "ai.teleport: an attack slower than reaction time + startup is timed for the read (reactionFrames)"
                : "ai.teleport: every attack is linear; one landing after he has gone whiffs");
      emit(stepFor(them, m.input, me));  // pending
      Step s = stepFor(me, t.input, them);
      s.resolves = Outcome::Whiff;
      if (!timed) s.delay = 0;
      emit(std::move(s));
      const Int left = session_.advOn(me, them);  // the engine worked out who recovers first
      advFresh_ = left != 0;
      advGuarantees_ = false;
      if (left > 0) whiffPunish_ = std::make_pair(me, left);
      return;
    }
    if (parry) {  // nothing to catch: the parry whiffs and he arrives while it recovers
      whiffs(them, c, me, false);
      const Int left = landing(*c.move, theirAdv) + c.move->whiffRecovery - gone - t.tp.arrivalRead;
      move(me, t.input, them);
      if (left > 0) whiffPunish_ = std::make_pair(me, left);
      return;
    }
    move(me, t.input, them);
    advFresh_ = false;
    if (c.intent == Intent::Sidestep) { move(them, "sidestep", me); return; }
    if (c.intent == Intent::Backdash) { move(them, "back dash", me); return; }
    if (c.intent == Intent::Stance) { enterStance(them, c, me); return; }
    // Blocking or walking: they can see it. They punish the arrival if they react inside it.
    const Profile* p = profile(them);
    const Int react = std::max<Int>(0, -theirAdv) + (p ? p->reactionFrames + rng_.below(std::max<Int>(1, p->reactionSpread)) : 12);
    const Int window = gone + t.tp.arrival - react;
    hit("ai.teleport: a waiting fighter reacts at reactionFrames and punishes the arrival if a move fits");
    if (window > 0 && rng_.below(100) < (p ? p->punishRate : 100)) freeHit(them, me, window, session_.view(me), "punishes the arrival");
  }

  static bool attacks(const Choice& c) { return c.move && (c.intent == Intent::Attack || c.intent == Intent::Throw); }

  void resolve(const std::string& a, const Choice& ca, Int advA, const FighterView& va, const std::string& b, const Choice& cb, Int advB,
               const FighterView& vb) {
    if (ca.teleport || cb.teleport) {
      if (ca.teleport && cb.teleport) {
        move(a, ca.teleport->input, b);
        move(b, cb.teleport->input, a);
        advFresh_ = false;
      } else if (ca.teleport) teleports(a, *ca.teleport, advA, b, cb, advB);
      else teleports(b, *cb.teleport, advB, a, ca, advA);
      return;
    }
    const bool atkA = attacks(ca), atkB = attacks(cb);
    const bool parA = ca.intent == Intent::Parry && ca.move, parB = cb.intent == Intent::Parry && cb.move;

    // Neither commits: movement only.
    if (!atkA && !atkB && !parA && !parB) {
      bool any = false;
      for (int i = 0; i < 2; ++i) {
        const Choice& c = i == 0 ? ca : cb;
        const std::string& me = i == 0 ? a : b;
        const std::string& them = i == 0 ? b : a;
        if (c.intent == Intent::Sidestep) { move(me, "sidestep", them); any = true; }
        else if (c.intent == Intent::Backdash) { move(me, "back dash", them); any = true; }
        else if (c.intent == Intent::Walk) { approach(me, them); any = true; }
        else if (c.intent == Intent::Stance) { enterStance(me, c, them); any = true; }
      }
      if (!any) walkIn(inGuardingStance(a) && !inGuardingStance(b) ? b : a, inGuardingStance(a) && !inGuardingStance(b) ? a : b);  // both block: someone has to move (not out of a stance)
      advFresh_ = session_.advOn(a, b) != 0;  // what movement didn't use up
      advGuarantees_ = false;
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
      if (parA && cb.move->kind == "throw") { whiffs(a, ca, b, false); land(b, cb, a); return; }
      if (parB && ca.move->kind == "throw") { whiffs(b, cb, a, false); land(a, ca, b); return; }
      // A parry catches any strike that reaches the parrier, however far it came from: the parry
      // wins even when the strike outranges it (Jacob, 2026-12-21). A strike that falls short
      // whiffs, and so does the parry (choose() skips the reach check for parries).
      if (parA != parB) {
        const std::string& pr = parA ? a : b;
        const std::string& st = parA ? b : a;
        const Choice& cp = parA ? ca : cb;
        const Choice& cs = parA ? cb : ca;
        if (!inReach(*cs.move, st, pr)) {
          // The strike falls short: both whiff. Whoever is still recovering can be punished, for the
          // frames the other recovers first (a slow parry's long whiff is the usual case).
          whiffs(st, cs, pr, false);
          whiffs(pr, cp, st, false);
          advFresh_ = false;
          const Int pRec = cp.move->whiffRecovery, sRec = cs.move->whiffRecovery;
          if (pRec != sRec) whiffPunish_ = pRec > sRec ? std::make_pair(st, pRec - sRec) : std::make_pair(pr, sRec - pRec);
          return;
        }
        // Up in time, the parry still misses a strike outside its window, range or filter. It whiffs,
        // and the strike lands on a fighter who isn't guarding.
        const Int lp = parA ? la : lb, ls = parA ? lb : la;
        if (ls >= lp) {
          const MoveOption& pm = *cp.move;
          const ParryCatch pc = parryCatches(pm.catchLimbs, pm.catchHeights, cs.move->limb, cs.move->height);
          // Blind, the parry's window opens at lp. A strike slow enough to react to (the parrier's
          // reaction time plus the parry's startup) can be timed instead, and is caught.
          const Profile* pp = profile(pr);
          const Int react = pp ? pp->reactionFrames + rng_.below(std::max<Int>(1, pp->reactionSpread)) : 12;
          const bool reacted = ls >= lp + react;
          if (reacted) hit("ai.parry: a strike slower than reaction time + parry startup is timed and caught (reactionFrames, as for throw breaks)");
          const bool late = !reacted && pm.catchWindow > 0 && ls >= lp + pm.catchWindow;
          const bool far = pm.catchRange && gap(st, pr) > *pm.catchRange;
          if (late || far || !pc.caught) {
            hit(late ? "ai.parry: the strike lands after the parry's catch window"
                     : far ? "ai.parry: the strike is thrown from beyond the parry's catch range" : "ai.parry: the parry doesn't catch that limb or height");
            whiffs(pr, cp, st, false);
            land(st, cs, pr);
            return;
          }
          if (!pc.why.empty()) hit("ai.parry: an untagged strike is caught by a filtered parry (provisional)");
        }
      }
      const Int diff = la > lb ? la - lb : lb - la;
      const bool strikes = ca.move->kind == "strike" && cb.move->kind == "strike";
      if (diff < rules_.clock.activeFrames && strikes) {
        // A clash (Dragon Ball FighterZ): the active frames meet, both cancel.
        const bool aFirst = la >= lb;  // the later one is pending, the earlier one resolves it
        const std::string& first = aFirst ? a : b;
        const std::string& second = aFirst ? b : a;
        emit(stepFor(first, (aFirst ? ca : cb).move->input, second));
        Step s = stepFor(second, (aFirst ? cb : ca).move->input, first);
        s.outcome = Outcome::Clash;
        emit(std::move(s));
        advFresh_ = true;
        advGuarantees_ = false;
        return;
      }
      // Ties that can't clash: a parry catches a strike landing on its frame; a strike beats a throw.
      auto tieRank = [](const MoveOption& m) { return m.kind == "parry" ? 2 : m.kind == "strike" ? 1 : 0; };
      if (diff == 0) hit("ai.tie: same-frame landings that can't clash: parry beats strike, strike beats throw");
      const bool aWins = diff == 0 ? tieRank(*ca.move) > tieRank(*cb.move) : la < lb;
      if (diff == 0 && tieRank(*ca.move) == tieRank(*cb.move)) {  // two throws: neither lands
        walkIn(a, b);
        return;
      }
      const std::string& w = aWins ? a : b;
      const std::string& l = aWins ? b : a;
      const Choice& cw = aWins ? ca : cb;
      const Choice& cl = aWins ? cb : ca;
      // Power Crush and evasion: the faster strike lands during the slower strike's armour frames
      // (absorbed, and the armoured move lands) or its evasive frames (whiffs, and it lands).
      if (diff > 0 && cw.move->kind == "strike" && cl.move->kind == "strike" && (cl.move->armour || cl.move->evasive)) {
        const Int offset = std::max<Int>(0, -(aWins ? advB : advA));  // frames before the slower one starts
        const Int at = (aWins ? la : lb) - offset;                     // its own frame when the faster one lands
        const auto covers = [at](const std::optional<std::pair<Int, Int>>& f) { return f && f->first <= at && at <= f->second; };
        const bool armoured = covers(cl.move->armour), evades = !armoured && covers(cl.move->evasive);
        if (armoured || evades) {
          hit(armoured ? "ai.armour: a strike landing in the armour frames is absorbed; the armoured move lands"
                       : "ai.evasive: a strike landing in the evasive frames whiffs; the evasive move lands");
          emit(stepFor(l, cl.move->input, w));  // pending
          Step fast = stepFor(w, cw.move->input, l);
          fast.outcome = armoured ? Outcome::Absorbed : Outcome::Whiff;
          fast.note = armoured ? "into armour" : "into evasive frames";
          emit(std::move(fast));
          const FighterView lv = session_.view(l);
          if (lv.snap.ko || lv.bodiless || lv.snap.health <= 0) {  // the hit through armour killed them: their attack is gone
            advFresh_ = false;
            return;
          }
          Step r = stepFor(l, "—", w);
          r.target.reset();
          r.resolves = Outcome::Hit;
          floorFor(r, *cl.move);
          emit(std::move(r));
          advFresh_ = true;
          advGuarantees_ = !knockedDown();
          return;
        }
      }
      emit(stepFor(l, cl.move->input, w));  // pending, then interrupted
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
      if (cdef.intent == Intent::Sidestep) move(def, "sidestep", att);
      else if (cdef.intent == Intent::Backdash) move(def, "back dash", att);
      else if (cdef.intent == Intent::Walk) move(def, "walk in", att);
      else if (cdef.intent == Intent::Stance) enterStance(def, cdef, att);
      whiffs(att, catt, def, true);
      return;
    }
    const MoveOption& m = *catt.move;
    if (const Profile* rp = profile(def); rp && rp->reactRate > 0 && m.kind == "strike" && inReach(m, att, def) && cdef.intent != Intent::Stance &&
                                          rng_.below(100) < rp->reactRate) {
      const Int sees = rp->reactionFrames + rng_.below(std::max<Int>(1, rp->reactionSpread)) + std::max<Int>(0, -defAdv);
      const Int lands = landing(m, attAdv);
      if (!m.tracks && lands > sees + dv.sidestepEvade) {
        hit("ai.react: a strike slower than reaction time + the sidestep is sidestepped on sight");
        move(def, "sidestep", att);
        whiffs(att, catt, def, true);
        return;
      }
      if (cdef.intent == Intent::Walk && lands > sees) {
        hit("ai.react: a strike slower than reaction time is blocked on sight");
        Step s = stepFor(att, m.input, def);
        s.outcome = Outcome::Block;
        emit(std::move(s));
        advFresh_ = true;
        advGuarantees_ = true;
        return;
      }
    }
    if (cdef.intent == Intent::Stance) {
      if (!inReach(m, att, def)) { enterStance(def, cdef, att); whiffs(att, catt, def, true); return; }
      if (m.kind == "throw") { enterStance(def, cdef, att); Step s = stepFor(att, m.input, def); throwLands(att, m, def, s); return; }  // throws beat it
      if (landing(m, attAdv) <= cdef.stance->startup + std::max<Int>(0, -defAdv)) { land(att, catt, def); return; }  // hit during the entry
      enterStance(def, cdef, att);
      const Kit* dk = kits_.find(def);
      const KitState* st = nullptr;
      if (dk) for (const auto& sid : session_.view(def).snap.inStates) if (const KitState* x = dk->states.find(sid); x && x->guarding) st = x;
      if (!st) { land(att, catt, def); return; }  // not a guarding stance: the strike lands
      Step s = stepFor(att, m.input, def);
      s.outcome = Outcome::Block;
      emit(std::move(s));
      advFresh_ = true;
      advGuarantees_ = true;
      return;
    }
    if (cdef.intent == Intent::Sidestep) {
      move(def, "sidestep", att);
      const Int evadeAt = std::max<Int>(0, -defAdv) + dv.sidestepEvade;
      hit("ai.sidestep: every attack is linear; a sidestep evades one that lands after the burst clears its path");
      if (!m.tracks && landing(m, attAdv) > evadeAt) whiffs(att, catt, def, true);
      else land(att, catt, def);
      return;
    }
    if (cdef.intent == Intent::Backdash) {
      // The back dash clears the attack once it has covered the distance to the edge of its reach.
      // An attack that lands sooner catches the fighter mid-dash (not guarding); later, it whiffs.
      const Int need = m.reach - gap(att, def) + 1;
      const Int clearAt = need <= 0 ? 0 : session_.backDashFrameToCover(def, need) + std::max<Int>(0, -defAdv);
      hit("ai.backdash: an attack landing before the back dash leaves its reach catches it mid-dash");
      if (m.kind == "strike" && landing(m, attAdv) < clearAt) { land(att, catt, def); return; }
      move(def, "back dash", att);
      if (!inReach(m, att, def)) whiffs(att, catt, def, true);
      else land(att, catt, def);
      return;
    }
    if (cdef.intent == Intent::Walk) move(def, "walk in", att);
    if (!inReach(m, att, def)) { whiffs(att, catt, def, true); return; }
    if (cdef.intent == Intent::Block && m.kind == "strike") {
      const Profile* p = profile(def);
      const bool shamed = std::find(dv.snap.conditions.begin(), dv.snap.conditions.end(), "Shame") != dv.snap.conditions.end();
      const bool pg = !shamed && rng_.below(100) < (p ? p->perfectGuardRate : 0);
      Step s = stepFor(att, m.input, def);
      s.outcome = pg ? Outcome::PerfectGuard : Outcome::Block;
      emit(std::move(s));
      advFresh_ = true;
      advGuarantees_ = true;
      return;
    }
    if (m.kind == "throw") { Step s = stepFor(att, m.input, def); throwLands(att, m, def, s); return; }
    land(att, catt, def);
  }

  // A throw connects on someone who isn't attacking: they may break it. The break frame sets the
  // advantage (frame 12 is 0/0), and the button has to be right.
  // A seed or Wither can take a fighter down before the attack aimed at them lands.
  bool gone(const std::string& id) { const FighterView v = session_.view(id); return v.snap.ko || v.bodiless; }
  void throwLands(const std::string& att, const MoveOption& m, const std::string& def, Step& s) {
    if (gone(def)) return;
    (void)att;
    const Profile* p = profile(def);
    s.outcome = Outcome::Hit;
    if (rules_.throwBreak && !m.breakInput.empty() && p && rng_.below(100) < p->breakRate) {
      const ThrowBreak& tb = *rules_.throwBreak;
      const Int frame = std::max(tb.earliest, p->reactionFrames + rng_.below(std::max<Int>(1, p->reactionSpread)));
      std::string pressed = m.breakInput;
      if (rng_.below(100) >= p->breakRead) {  // a guess among the three break buttons
        static const char* buttons[] = {"1", "2", "1+2"};
        pressed = buttons[rng_.below(3)];
      }
      hit("throwBreak: break frame sets advantage (12 = 0/0), the button must match");
      if (frame <= tb.latest && pressed == m.breakInput) {
        s.outcome = Outcome::Broken;
        s.breakFrame = frame;
        s.breakInput = pressed;
      }
    }
    const bool broken = s.outcome == Outcome::Broken;
    emit(std::move(s));
    advFresh_ = true;
    advGuarantees_ = broken ? false : !knockedDown();
  }

  void land(const std::string& att, const Choice& c, const std::string& def) {
    if (gone(def)) return;
    Step s = stepFor(att, c.move->input, def);
    s.outcome = Outcome::Hit;
    floorFor(s, *c.move);
    emit(std::move(s));
    advFresh_ = true;
    advGuarantees_ = !knockedDown();
  }
  void whiffs(const std::string& att, const Choice& c, const std::string& def, bool punishable) {
    Step s = stepFor(att, c.move->input, def);
    s.outcome = Outcome::Whiff;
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
