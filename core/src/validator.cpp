// Port of legacy-ts/src/engine.ts. Function names, message text and the order of every side effect match
// the TypeScript, because the JSON report has to be byte-identical. Where the TS relies on JS
// truthiness (empty string, 0, null and undefined are all "false"), the comment says so.
//
// C++ notes:
// - Fighters live in one OrderedMap<F> that is fully built before the fight runs, so raw F* pointers
//   into it stay valid for the whole run (the map never grows after construction). They're
//   non-owning, like a C# reference to an object someone else keeps alive.
// - Pending attacks are compared by a serial number instead of object identity.

#include "unbounded/validator.hpp"

#include <algorithm>
#include <deque>
#include <set>

namespace ub {

const char* issueCodeName(IssueCode c) {
  switch (c) {
    case IssueCode::UNKNOWN_MOVE: return "UNKNOWN_MOVE";
    case IssueCode::RESOURCE_BELOW_COST: return "RESOURCE_BELOW_COST";
    case IssueCode::REQUIREMENT_UNMET: return "REQUIREMENT_UNMET";
    case IssueCode::ARENA_CONTRADICTION: return "ARENA_CONTRADICTION";
    case IssueCode::FRAME_MISMATCH: return "FRAME_MISMATCH";
    case IssueCode::ADVANTAGE_MISMATCH: return "ADVANTAGE_MISMATCH";
    case IssueCode::LEDGER_MISMATCH: return "LEDGER_MISMATCH";
    case IssueCode::WINDOW_MISS: return "WINDOW_MISS";
    case IssueCode::UNRESOLVED_ATTACK: return "UNRESOLVED_ATTACK";
    case IssueCode::RULE_UNDEFINED: return "RULE_UNDEFINED";
    case IssueCode::UNTIMED: return "UNTIMED";
    case IssueCode::PROVISIONAL: return "PROVISIONAL";
  }
  return "?";
}

std::string stepText(const StepN& n) {
  if (const Int* i = std::get_if<Int>(&n)) return std::to_string(*i);
  return std::get<std::string>(n);
}

namespace {

const char* outcomeName(Outcome o) {
  switch (o) {
    case Outcome::Hit: return "hit";
    case Outcome::Block: return "block";
    case Outcome::PerfectGuard: return "perfect-guard";
    case Outcome::Whiff: return "whiff";
    case Outcome::Absorbed: return "absorbed";
    case Outcome::Interrupted: return "interrupted";
    case Outcome::Clash: return "clash";
    case Outcome::Broken: return "broken";
  }
  return "?";
}

// JS template-literal formatting of a frame advantage: +3, ±0, −4 (U+2212 minus).
std::string fmt(Int n) { return n > 0 ? "+" + std::to_string(n) : n == 0 ? "±0" : "−" + std::to_string(-n); }

std::string join(const std::vector<std::string>& v, std::string_view sep) {
  std::string out;
  for (std::size_t i = 0; i < v.size(); ++i) { if (i) out += sep; out += v[i]; }
  return out;
}

bool startsWith(std::string_view s, std::string_view p) { return s.substr(0, p.size()) == p; }

std::string trim(std::string_view s) {
  auto ws = [](char c) { return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\f' || c == '\v'; };
  std::size_t b = 0, e = s.size();
  while (b < e && ws(s[b])) ++b;
  while (e > b && ws(s[e - 1])) --e;
  return std::string(s.substr(b, e - b));
}

bool truthy(const std::optional<std::string>& s) { return s && !s->empty(); }

// A JS value as the claim checks see it: nullopt is `undefined`.
using JsVal = std::optional<Value>;
JsVal num(Int n) { Value v; v.kind = Value::Kind::Number; v.number = n; return v; }
JsVal str(std::string s) { Value v; v.kind = Value::Kind::String; v.text = std::move(s); return v; }
JsVal boolean(bool b) { Value v; v.kind = Value::Kind::Bool; v.flag = b; return v; }
JsVal null() { return Value{}; }

bool strictEq(const JsVal& a, const Value& b) {
  if (!a) return false;
  if (a->kind != b.kind) return false;
  switch (b.kind) {
    case Value::Kind::Number: return a->number == b.number;
    case Value::Kind::String: return a->text == b.text;
    case Value::Kind::Bool: return a->flag == b.flag;
    case Value::Kind::Null: return true;
    case Value::Kind::Other: return false;  // objects and arrays are never === a fresh value
  }
  return false;
}

std::string jsString(const JsVal& v) {
  if (!v) return "undefined";
  switch (v->kind) {
    case Value::Kind::Number: return std::to_string(v->number);
    case Value::Kind::String: return v->text;
    case Value::Kind::Bool: return v->flag ? "true" : "false";
    case Value::Kind::Null: return "null";
    case Value::Kind::Other: return v->text;
  }
  return "";
}

struct Vuln {
  std::string state;
  std::optional<Int> window;
  bool convertible = false;
  std::optional<std::string> outOfRange;  // set when the attacker can't reach this state in its window
};

struct LastAct { std::string input; std::optional<Outcome> outcome; };
struct Stack { Int n = 0; std::string by; Int dormant = 0; };  // dormant ≤ n; active = n − dormant
struct CitationMark { std::string input, by; Int at = 0; };
struct ZoneIn { std::string id, by, name; Int until = 0, percent = 0, acc = 0; };

struct Seed { Int serial = 0; bool body = false; std::string on; Int at = 0; bool lasting = false; bool left = false; };  // `on`: whoever it's in, or at whose feet. `left`: they've stepped off it
struct WitherOn { Int n = 0, until = 0, acc = 0; std::string by; };

struct F {
  std::string id, name, group;
  const Kit* kit = nullptr;
  MovementProfile move;
  OrderedMap<ResourceDef> resDefs;
  Int tier = 0;
  std::optional<TierUp> tierUp;
  Int health = 0, guard = 0, exhaustion = 0;
  OrderedMap<Int> res;
  OrderedSet conditions, inStates;
  OrderedMap<Stack> stacks;  // inflicted on this fighter
  OrderedMap<Int> damageRemainder;  // health lost not yet converted by damageTakenPer
  Int hitsNormal = 0, hitsConversion = 0;
  std::optional<Vuln> vulnerable;
  std::optional<Int> adv;
  bool airborne = false, airUsed = false;
  std::optional<Int> landingDue;
  bool rebound = false, guarding = false, bodiless = false, ko = false;
  std::optional<std::string> koAt;
  std::optional<LastAct> last;
  std::optional<Move> stored;  // Μίμησις slot: a copy of the stored move, startup penalty applied
  std::string storedFrom;
  bool lastPG = false;
  // clock (Phase 2): the frame of the last effort (attack, block, dash), block, and contact
  Int lastEffort = 0, lastBlock = 0, lastContact = 0;
  Int restAcc = 0, guardAcc = 0;  // sub-point accumulators: 60 = one point
  bool effortMark = false, blockMark = false, contactMark = false;  // set this step; timers start when the step ends
  OrderedMap<Int> drainAcc;
  OrderedMap<Int> stateSince;  // frame each state was entered (stance time limits)
  std::optional<Int> haltedUntil;  // Collapse
  // §6a (multi-fighter)
  bool present = true;                  // false until they act or are targeted: not a default target before that
  OrderedMap<Int> advVs;                // per-pair fights: this fighter's advantage on each opponent
  std::optional<std::string> lastWhiff; // the last input that whiffed (empty slots and disabled inputs count)
  std::optional<CitationMark> citation; // Momus: a mark on one input
  OrderedMap<Int> indicted;             // input → Indicted stacks
  std::vector<ZoneIn> zones;            // zones this fighter stands in (no positions: the zone's target stays in it)
  Int exchangesNoMove = 0;              // exchanges with a noRest fighter since this fighter last moved
  std::optional<std::string> noRest;    // name of the passive denying rest (Εξάντληση)
  Int lastHit = 0; bool hitMark = false;  // clock: the end of the last step this fighter was hit
  std::optional<Int> numbUntil;         // clock: Numb expiry
  std::optional<std::string> downedBy;  // the terminal state that put them down (quick-rise check)
  OrderedMap<Int> distVs;               // 1-D distance: mm to each opponent (fight.distance on)
  std::optional<Int> room;              // mm of floor behind them, up to the arena edge (fight.arenaLength)
  // seasons and seeds
  std::vector<Seed> seeds;              // planted by this fighter, oldest first
  std::optional<Int> pin;               // the serial of the body seed pinning this fighter
  std::optional<WitherOn> wither;
};

struct Attack {
  Int serial = 0;
  F* attacker = nullptr;
  F* target = nullptr;
  const Move* move = nullptr;
  std::string token;
  std::optional<Int> startup;
  Int recoveryPenalty = 0;
  Int stageRecovery = 0;  // clock: the stage's extra recovery frames when the attack started
  std::optional<Int> advAtStart;
  std::optional<Vuln> wasVulnerable;
  std::optional<KitState::Enhance> enhanced;  // set if a state the attacker was in enhances this move
  const Step* step = nullptr;
  bool evaded = false;  // its evasive frames dodged an attack (hitStateIfEvaded)
  Int caughtReach = 0;  // a parry connects wherever the strike it caught reaches
};

struct Loc {
  Int round = 0;
  std::string roundName;
  std::optional<StepN> step;
  std::optional<std::string> actor, input;
  bool inferred = false;
};

std::string stepOrUndefined(const Loc& l) { return l.step ? stepText(*l.step) : "undefined"; }

struct StartupInfo { std::optional<Int> total, base; std::vector<std::string> mods; };

class Validator {
 public:
  Validator(const Fight& fight, const Rules& rules, const OrderedMap<Kit>& kits, const RunOptions& opts)
      : fight_(fight), rules_(rules), kits_(kits), opts_(opts), arena_(fight.arena) {
    arena_.hasWalls = true;  // `arena.walls ??= {}`
  }

  Report run();
  // Phase 3: the same run, one step at a time. Steps and rounds must outlive the Validator
  // (pending attacks point at their step).
  void begin();
  void beginRound(const Round& round);
  void step(const Step& step);
  void endRound();
  Report finish();

  // Phase 3 reads: what a player would see, and what the fighter's own kit allows right now.
  const LedgerRow& lastRow() const { return rr_.rows.back(); }
  Int frame() const { return now_ + carry_; }
  // Phase 3: apply the time the last step took now, so what a player reads is what the next step
  // starts from. The notes go on the next step's row, exactly as if it had applied them.
  Int backDashFrameToCover(const std::string& id, Int mm) {
    const F* f = fighter(id);
    return f ? f->move.backDash.frameToCover(mm) : 0;
  }
  void settle() {
    if (!opts_.clock || carry_ <= 0) return;
    tick(carry_, settled_);
    carry_ = 0;
  }
  std::size_t errorCount() const { return errors_.size(); }
  Int gapPublic(const std::string& id, const std::string& other) {
    const F* f = fighter(id);
    const F* o = fighter(other);
    return f && o && distanceOn() ? gap(*f, *o) : 0;
  }
  Int advOnPublic(const std::string& id, const std::string& other) {
    const F* f = fighter(id);
    const F* o = fighter(other);
    if (!f) return 0;
    if (fight_.perPairAdvantage) return advOn(*f, o).value_or(0);
    return f->adv.value_or(0);
  }
  FighterView view(const std::string& id) {
    FighterView v;
    F* f = fighter(id);
    if (!f) return v;
    v.id = id;
    v.snap = snapshot(*f);
    v.airborne = f->airborne;
    v.bodiless = f->bodiless;
    v.halted = f->haltedUntil && frame() < *f->haltedUntil;
    if (f->vulnerable) {
      v.vulnerable = f->vulnerable->state;
      v.window = f->vulnerable->window;
      v.convertible = f->vulnerable->convertible;
      if (f->vulnerable->state == "downed" && f->downedBy)
        if (const Terminal* t = rules_.terminal.find(*f->downedBy); t && t->quickRise) v.quickRise = "quick-rise";
    }
    if (f->kit->cycle) v.seedFuse = f->kit->cycle->fuseFrames;
    v.pinned = f->pin.has_value();
    if (const StateRule* sr = f->vulnerable ? rules_.states.find(f->vulnerable->state) : nullptr; sr && sr->followUpFrames && v.window)
      v.window = std::min(*v.window, *sr->followUpFrames);
    if (const Season* s = seasonOf(*f)) v.canTurn = canTurn(*f) && s;
    v.grabEscape = grabEscape(*f);
    v.sidestepEvade = f->move.sidestep.clearFrame.value_or(f->move.sidestep.frames);
    v.forwardDash = f->conditions.has("Spent") ? f->move.spentForwardDash.distance : f->move.forwardDash.distance;
    // A dash that tips the fighter into Spent covers the Spent distance (the condition lands first).
    for (const Stage& st : rules_.exhaustion.stages)
      if (st.name == "Spent" && !f->conditions.has("Spent") && f->exhaustion < st.min && f->exhaustion + rules_.exhaustion.dash >= st.min)
        v.forwardDash = std::min(v.forwardDash, f->move.spentForwardDash.distance);
    v.backDash = f->move.backDash.distance;
    v.room = f->room;
    if (!f->airborne && !f->pin && !f->vulnerable) {
      for (const auto& [oid, o] : fighters_) for (const Seed& s : o.seeds) if (!s.body && !s.left && s.on == f->id) v.seedsUnderfoot += 1;
      if (v.seedsUnderfoot > 0)
        for (const char* token : {"sidestep", "walk in"}) {
          const Movement* mv = rules_.movement.find(token);
          if (!mv) continue;
          const auto at = clearFrames(*mv, *f, movementFrames(*mv, token, *f, Loc{}));
          if (at && (!v.stepOff || *at < v.stepOff->second)) v.stepOff = std::make_pair(std::string(token), *at);
        }
    }
    return v;
  }
  // Stance entries the fighter can use now: state moves that enter a state they aren't in.
  std::vector<MoveOption> stances(const std::string& id) {
    std::vector<MoveOption> out;
    F* fp = fighter(id);
    if (!fp || fp->ko || fp->bodiless) return out;
    F& f = *fp;
    if (f.kit->cycle) { setups(f, out); return out; }
    for (const Move& m : f.kit->moves) {
      if (m.kind != "state" || m.tier > f.tier) continue;
      std::string sid;
      for (const auto& e : m.effects) if (startsWith(e, "enterState:")) sid = e.substr(std::string_view("enterState:").size());
      if (sid.empty() || f.inStates.has(sid) || !f.kit->states.find(sid)) continue;
      bool ok = true;
      for (const auto& r : m.requirements) if (r.type == Requirement::Type::Bodiless || reqFailure(r, f)) ok = false;
      for (const auto& [rid, c] : m.cost) if (resOr0(f, rid) < c) ok = false;
      if (disabledBy(f, m, m.input)) ok = false;
      if (!ok) continue;
      MoveOption o;
      o.input = m.input;
      o.kind = "state:" + sid;
      const StartupInfo su = startupOf(m, f);
      o.startup = su.total.value_or(0);
      out.push_back(std::move(o));
    }
    return out;
  }

  std::vector<TeleportOption> teleports(const std::string& id) {
    std::vector<TeleportOption> out;
    F* fp = fighter(id);
    if (!fp || fp->ko || fp->bodiless || fp->airborne) return out;
    for (const Move& m : fp->kit->moves) {
      if (!m.teleport || m.tier > fp->tier || disabledBy(*fp, m, m.input)) continue;
      out.push_back(TeleportOption{m.input, startupOf(m, *fp).total.value_or(0), *m.teleport});
    }
    return out;
  }

  std::vector<MoveOption> options(const std::string& id) {
    std::vector<MoveOption> out;
    F* fp = fighter(id);
    if (!fp || fp->ko || fp->bodiless) return out;
    F& f = *fp;
    std::set<std::string> seen;
    for (const Move& m : f.kit->moves) {
      if (m.kind != "strike" && m.kind != "throw" && m.kind != "parry") continue;
      if (m.tier > f.tier || seen.count(m.input) || m.behindOnly) continue;
      bool ok = true;
      for (const auto& r : m.requirements) {
        if (r.type == Requirement::Type::Bodiless) ok = false;
        else if (reqFailure(r, f)) ok = false;
      }
      for (const auto& [rid, c] : m.cost) if (resOr0(f, rid) < c) ok = false;
      if (disabledBy(f, m, m.input)) ok = false;
      if (!ok) continue;
      seen.insert(m.input);  // the engine uses the first variant that passes; so do we
      const StartupInfo su = startupOf(m, f);
      if (!su.total) continue;
      MoveOption o;
      o.input = m.input;
      o.kind = m.kind;
      o.startup = *su.total;
      const Int* def = rules_.clock.recovery.find(m.kind);
      o.whiffRecovery = rules_.clock.activeFrames + m.whiffRecovery.value_or(m.recovery.value_or(def ? *def : 0));
      o.onBlock = m.onBlock;
      o.onHit = m.onHit;
      o.damage = m.damage;
      o.downedOnly = m.downedOnly;
      if (m.seedBonus) o.damage = m.damage.value_or(0) + m.seedBonus * static_cast<Int>(f.seeds.size());
      if (m.hasHitEffect("pin")) if (const Season* n = nextSeason(f)) o.damage = n->burst.damage;  // turned while it's in them
      o.hitState = m.hitState;
      o.counterHitState = m.counterHitState;
      o.airTargetOnly = m.airTargetOnly;
      o.reach = reachOf(f, m, m.input);
      o.hitsGrounded = hitsGrounded(m, m.input);
      if (m.kind == "throw" && !m.unbreakable && rules_.throwBreak) o.breakInput = breakButton(m);
      o.armour = m.armour;
      o.evasive = m.evasive;
      o.roles = m.roles.empty() ? deriveRoles(o) : m.roles;
      o.limb = m.limb;
      o.height = m.height;
      o.catchWindow = m.catchWindow.value_or(rules_.parryCatchWindow.value_or(0));
      o.catchRange = m.catchRange;
      o.catchLimbs = m.catchLimbs;
      o.catchHeights = m.catchHeights;
      if (m.tracks) o.tracks = *m.tracks;
      else for (const auto& r : o.roles)
        if (std::find(rules_.trackingRoles.begin(), rules_.trackingRoles.end(), r) != rules_.trackingRoles.end()) o.tracks = true;
      out.push_back(std::move(o));
    }
    return out;
  }

 private:
  Report report_;
  ReportRound rr_;
  Loc rloc_{};
  std::size_t roundsBegun_ = 0;
  bool roundHadKO_ = false;
  const Fight& fight_;
  const Rules& rules_;
  const OrderedMap<Kit>& kits_;
  const RunOptions opts_;
  Arena arena_;
  Int now_ = 0;    // clock: the current frame
  Int carry_ = 0;  // clock: frames the previous step took, applied when the next one starts
  std::vector<std::string> settled_;  // notes from settle(), for the next step's row
  bool carryNeutral_ = true;  // clock: the previous step was neutral (no attack, respawn, pending attack or vulnerable fighter)
  bool stepBusy_ = false;
  std::vector<Issue> errors_, warnings_;
  std::set<std::string> warnedOnce_, koReported_;
  OrderedMap<F> fighters_;
  std::vector<Attack> pendings_;
  std::vector<std::string> pendingNotes_;
  std::optional<Int> teleportAdv_;  // this step teleported through an attack: the advantage it leaves
  Int nextSerial_ = 1;

  // ---------- issues ----------
  void issue(bool error, IssueCode code, const Loc& loc, std::string message) {
    Issue i;
    i.error = error;
    i.code = code;
    i.round = loc.round;
    i.roundName = loc.roundName;
    i.step = loc.step;
    i.actor = loc.actor;
    i.input = loc.input;
    i.inferred = loc.inferred;
    i.message = std::move(message);
    (error ? errors_ : warnings_).push_back(std::move(i));
  }
  void err(IssueCode c, const Loc& l, std::string m) { issue(true, c, l, std::move(m)); }
  void warn(IssueCode c, const Loc& l, std::string m) { issue(false, c, l, std::move(m)); }
  void warnOnce(const std::string& key, IssueCode code, const Loc& loc, std::string message) {
    if (!warnedOnce_.insert(key).second) return;
    warn(code, loc, std::move(message));
  }

  F* fighter(std::string_view id) { return fighters_.find(id); }

  // ---------- helpers ----------
  const Stage& stageOf(const F& f) const {
    const Stage* s = &rules_.exhaustion.stages.front();
    for (const auto& st : rules_.exhaustion.stages) if (f.exhaustion >= st.min) s = &st;
    return *s;
  }
  void updateStage(F& f) const {
    for (const char* c : {"Winded", "Spent", "Collapse"}) f.conditions.erase(c);
    const Stage& s = stageOf(f);
    if (s.min > 0) f.conditions.add(s.name);
  }
  void addExh(F& f, Int amount) const {
    f.exhaustion = std::min<Int>(100, f.exhaustion + amount);
    updateStage(f);
  }
  static Int resOr0(const F& f, std::string_view rid) {
    const Int* v = f.res.find(rid);
    return v ? *v : 0;
  }
  Int layerOf(const F& f) const {
    Int lv = 0;
    for (const auto& l : f.kit->layers)
      if (f.tier >= l.minTier && resOr0(f, l.resource) >= l.threshold) lv = std::max(lv, l.level);
    return lv;
  }
  static void clampRes(F& f, std::string_view rid) {
    const ResourceDef* def = f.resDefs.find(rid);
    if (!def) return;
    Int& v = f.res[rid];
    if (def->min) v = std::max(*def->min, v);
    if (def->max) v = std::min(*def->max, v);
  }
  void resourceEvent(F& f, const std::string& ev, const Loc& loc) {
    for (const auto& [rid, def] : f.resDefs) {
      if (def.minTier && f.tier < *def.minTier) continue;
      std::optional<Int> d;
      for (const auto& st : f.inStates) {
        if (d) break;
        if (const auto* m = def.eventsInState.find(st)) if (const Int* x = m->find(ev)) d = *x;
      }
      if (!d) if (const Int* x = def.events.find(ev)) d = *x;
      if (!d) {
        if (std::find(def.undefinedEvents.begin(), def.undefinedEvents.end(), ev) != def.undefinedEvents.end()) {
          warnOnce("undef-" + f.kit->id + "-" + rid + "-" + ev, IssueCode::RULE_UNDEFINED, loc,
                   f.kit->character + ": how \"" + ev + "\" changes " + rid + " is undefined (treated as no change).");
        }
        continue;
      }
      f.res[rid] = resOr0(f, rid) + *d;
      clampRes(f, rid);
    }
    checkTierUp(f);
  }
  void checkTierUp(F& f) {
    if (f.tierUp && f.tier < f.tierUp->tier && resOr0(f, f.tierUp->resource) >= f.tierUp->at) {
      f.tier = f.tierUp->tier;
      pendingNotes_.push_back(f.name + " reaches Tier " + std::to_string(f.tier));
    }
  }
  std::vector<F*> opponentsOf(const F& actor) {
    std::vector<F*> out;
    for (auto& [id, f] : fighters_) if (f.group != actor.group) out.push_back(&f);
    return out;
  }
  std::vector<F*> targetsOf(const F& actor, const Step& step, const Loc& loc) {
    std::optional<std::vector<std::string>> named = step.targets;
    if (!named && truthy(step.target)) named = std::vector<std::string>{*step.target};
    if (named) {
      std::vector<F*> out;
      for (const auto& t : *named) {
        F* f = fighter(t);
        if (!f) err(IssueCode::REQUIREMENT_UNMET, loc, "Target \"" + t + "\" isn't in this fight.");
        else out.push_back(f);
      }
      return out;
    }
    auto opp = opponentsOf(actor);
    // Fighters who haven't entered yet (start.present: false) aren't default targets.
    opp.erase(std::remove_if(opp.begin(), opp.end(), [](const F* f) { return !f->present; }), opp.end());
    if (opp.size() == 1) return opp;
    std::vector<F*> live;
    for (F* f : opp) if (!f->ko) live.push_back(f);
    if (live.size() == 1) return live;
    err(IssueCode::REQUIREMENT_UNMET, loc,
        actor.name + " has " + std::to_string(opp.size()) + " possible targets: the step needs a \"target\".");
    return {};
  }
  const Inflict* inflictOf(const F* src, std::string_view key) const {
    if (!src) return nullptr;
    for (const auto& i : src->kit->inflicts) if (i.key == key) return &i;
    return nullptr;
  }
  Int inflictedStartup(F& f) {
    Int add = 0;
    for (const auto& [key, s] : f.stacks) {
      const F* src = fighter(s.by);
      const Inflict* inf = inflictOf(src, key);
      if (!inf) continue;
      const Int doubled = inf->doubledInState && src->inStates.has(*inf->doubledInState) ? 2 : 1;
      add += (s.n - s.dormant) * inf->startupPerStack * doubled;
    }
    return add;
  }
  StartupInfo startupOf(const Move& m, F& f) {
    const Startup& s = m.startup;
    std::optional<Int> base;
    if (s.kind == Startup::Kind::Number) base = s.value;
    else if (s.kind == Startup::Kind::Split) {
      base = f.airborne ? s.air : s.ground;
      if (!base) base = s.ground;
      if (!base) base = s.air;
    }
    if (!base) return {};
    StartupInfo out;
    out.base = base;
    const Stage& stage = stageOf(f);
    const Int st = stage.startup.value_or(0);
    if (st) out.mods.push_back("+" + std::to_string(st) + "f " + stage.name);
    const Int inf = inflictedStartup(f);
    if (inf) {
      std::vector<std::string> parts;
      for (const auto& [k, v] : f.stacks) {
        const Inflict* i = inflictOf(fighter(v.by), k);
        if (v.n - v.dormant <= 0) continue;
        parts.push_back(std::to_string(v.n - v.dormant) + " " + (i ? i->label : k) + (i && i->dormant ? " active" : ""));
      }
      out.mods.push_back("+" + std::to_string(inf) + "f " + join(parts, ", "));
    }
    out.total = *base + st + inf;
    return out;
  }
  std::string stateName(const F& f, const std::string& sid) const {
    const KitState* st = f.kit->states.find(sid);
    return st ? st->name : sid;
  }
  std::optional<std::string> reqFailure(const Requirement& r, const F& f) const {
    using T = Requirement::Type;
    switch (r.type) {
      case T::Airborne: return f.airborne ? std::nullopt : std::optional<std::string>("must be airborne");
      case T::Bodiless: return f.bodiless ? std::nullopt : std::optional<std::string>("only from the bodiless state");
      case T::AfterHit:
        if (f.last && f.last->input == r.input && f.last->outcome == Outcome::Hit) return std::nullopt;
        return "only after " + r.input + " hits";
      case T::AfterPerfectGuard: return f.lastPG ? std::nullopt : std::optional<std::string>("only from a Perfect Guard");
      case T::InState: return f.inStates.has(r.state) ? std::nullopt : std::optional<std::string>("only in " + stateName(f, r.state));
      case T::MinResource:
        if (resOr0(f, r.resource) >= r.amount) return std::nullopt;
        return "needs " + r.resource + " ≥ " + std::to_string(r.amount) + " (has " + std::to_string(resOr0(f, r.resource)) + ")";
    }
    return std::nullopt;
  }
  Snapshot snapshot(const F& f) const {
    Snapshot s;
    s.name = f.name;
    if (f.group != f.id) s.group = f.group;
    s.tier = f.tier;
    s.ko = f.ko;
    s.inStates = f.inStates.items();
    for (const auto& [k, v] : f.stacks) {
      s.stacks.set(k, v.n);
      const Inflict* inf = inflictOf(fighters_.find(v.by), k);
      if (inf && inf->dormant) s.stacks.set(k + "Active", v.n - v.dormant);
    }
    s.health = f.health;
    s.guard = f.guard;
    s.exhaustion = f.exhaustion;
    for (const auto& [rid, v] : f.res) {
      const ResourceDef* d = f.resDefs.find(rid);
      if ((d && d->minTier ? *d->minTier : 0) <= f.tier) s.resources.set(rid, v);
    }
    s.layer = layerOf(f);
    s.conditions = f.conditions.items();
    if (f.ko) s.state = f.kit->koByHits && f.kit->koByHits->label ? *f.kit->koByHits->label : "KO";
    else if (f.bodiless) s.state = "bodiless";
    else if (f.vulnerable) s.state = f.vulnerable->state;
    s.adv = f.adv;
    if (fight_.perPairAdvantage) s.advVs = f.advVs;
    if (fight_.distance) s.distVs = f.distVs;
    for (const auto& [in, n] : f.indicted) s.marks.push_back("Indicted " + in + " ×" + std::to_string(n));
    if (f.citation) s.marks.push_back("Citation on " + f.citation->input);
    for (const auto& z : f.zones) s.marks.push_back("in " + z.name);
    if (f.noRest) s.marks.push_back(*f.noRest + " (no rest)");
    if (!f.seeds.empty()) {
      Int body = 0;
      for (const auto& sd : f.seeds) body += sd.body ? 1 : 0;
      s.marks.push_back("seeds: " + std::to_string(static_cast<Int>(f.seeds.size()) - body) + " floor, " + std::to_string(body) + " body");
    }
    if (f.pin) s.marks.push_back("Pinned");
    if (!f.present) s.marks.push_back("not yet in the fight");
    return s;
  }
  const Stratum* stratum(Int layer) const {
    for (const auto& s : arena_.strata) if (s.layer == layer) return &s;
    return nullptr;
  }
  std::string arenaSummary() const {
    std::vector<std::string> parts;
    for (const auto& [id, s] : arena_.sections) {
      const Stratum* st = stratum(s.layer);
      const std::string lim = st ? std::to_string(st->crackLimit) : "?";
      parts.push_back(s.state && *s.state == "crater"
                          ? "Section " + id + ": crater, layer-" + std::to_string(s.layer) + " floor at " + std::to_string(s.cracks) + "/" + lim + " cracks"
                          : "Section " + id + ": layer " + std::to_string(s.layer) + ", " + std::to_string(s.cracks) + "/" + lim + " cracks");
    }
    for (const auto& [id, w] : arena_.walls) {
      const std::string word = w.state == "intact" ? "intact" : w.state == "marked" ? "used once (next splat breaks it)" : w.state == "broken" ? "broken" : "undefined";
      parts.push_back("Wall " + id + ": " + word);
    }
    return join(parts, " · ");
  }

  // ---------- §6a: per-pair advantage ----------
  // In a per-pair fight, advantage is stored per (attacker, defender). `adv` still holds the latest
  // value for the report. In single-advantage fights both stay as before.
  void setAdv(F& att, F& def, Int x) {
    att.adv = x; def.adv = -x;
    if (fight_.perPairAdvantage) { att.advVs.set(def.id, x); def.advVs.set(att.id, -x); }
  }
  void resetAdv(F& att, F& def) {
    att.adv.reset(); def.adv.reset();
    if (fight_.perPairAdvantage) { att.advVs.erase(def.id); def.advVs.erase(att.id); }
  }
  std::optional<Int> advOn(const F& f, const F* other) const {
    if (!fight_.perPairAdvantage || !other) return f.adv;
    const Int* v = f.advVs.find(other->id);
    return v ? std::optional<Int>(*v) : std::nullopt;
  }

  // ---------- Phase 3: 1-D distance ----------
  // With fight.distance set, each pair of opponents has a gap (mm, centre-to-centre). Walks and dashes
  // change it, contact pushes them apart, and an attack beyond its reach can't connect.
  bool distanceOn() const { return fight_.distance.has_value(); }
  Int gap(const F& a, const F& b) const {
    const Int* g = a.distVs.find(b.id);
    return g ? *g : fight_.distance.value_or(0);
  }
  void setGap(F& a, F& b, Int mm) {
    mm = std::max<Int>(mm, 2 * rules_.movementBaseline.bodyRadius);
    a.distVs.set(b.id, mm);
    b.distVs.set(a.id, mm);
  }
  // `mover` ends `mm` from `other`. Backing up stops at the arena edge; when a hit did the pushing
  // (`recoil`), what's left moves the attacker back instead.
  void shift(F& mover, F& other, Int mm, bool recoil = false) {
    mm = std::max<Int>(mm, 2 * rules_.movementBaseline.bodyRadius);
    if (mover.room && other.room) {
      const Int d = mm - gap(mover, other);
      const Int own = std::min(d, *mover.room);  // negative: forward, which opens room behind
      *mover.room -= own;
      const Int rest = recoil ? std::min(d - own, *other.room) : 0;
      *other.room -= rest;
      mm = gap(mover, other) + own + rest;
    }
    setGap(mover, other, mm);
  }
  // Light (button 1), heavy (2, 3, 4) or throw reach from the character's movement profile, unless the move sets its own.
  Int reachOf(const F& f, const Move& m, const std::string& token) const {
    return moveReach(m, token, f.move);
  }
  bool hitsGrounded(const Move& m, const std::string& token) const {
    if (m.hitsGrounded) return true;
    for (const auto& p : rules_.groundHitInputs) if (startsWith(token, p)) return true;
    return false;
  }
  // The button that breaks a throw: the kit's, else the throw's own buttons ("f+1+2" → "1+2").
  static std::string breakButton(const Move& m) {
    if (m.breakInput) return *m.breakInput;
    const std::string& in = m.input;
    const std::size_t first = in.find_first_of("1234");
    return first == std::string::npos ? in : in.substr(first);
  }

  // ---------- §6a: conditions ----------
  const ConditionRule* condRule(std::string_view name) const {
    const std::size_t colon = name.find(':');
    return rules_.conditions.find(colon == std::string_view::npos ? name : name.substr(0, colon));
  }
  // Distinct conditions, whoever placed them: three Burden stacks are one condition (Combat State System).
  Int distinctConditions(const F& f) const {
    std::set<std::string> seen;
    for (const auto& c : f.conditions) {
      if (std::find(rules_.conditionCountExcludes.begin(), rules_.conditionCountExcludes.end(), c) != rules_.conditionCountExcludes.end()) continue;
      const std::size_t colon = c.find(':');
      seen.insert(colon == std::string::npos ? c : c.substr(0, colon));
    }
    for (const auto& [key, st] : f.stacks) {
      if (st.n <= 0) continue;
      const Inflict* inf = inflictOf(fighters_.find(st.by), key);
      if (inf && inf->countsAsCondition) seen.insert(inf->label);
    }
    return static_cast<Int>(seen.size());
  }
  // The resource Penia would drain: the first special resource the fighter has at this tier, else guard.
  std::optional<std::string> specialResource(const F& f) const {
    for (const auto& [rid, def] : f.resDefs) {
      if (def.minTier && f.tier < *def.minTier) continue;
      return rid;
    }
    return std::nullopt;
  }
  bool hasDeficit(const F& f) const {
    if (auto rid = specialResource(f)) {
      const ResourceDef* d = f.resDefs.find(*rid);
      return d && d->max && resOr0(f, *rid) < *d->max;
    }
    return f.guard < f.kit->guardMax;
  }
  // A condition is applied: Want (doublesNext) doubles it and is spent. Returns the multiplier.
  Int spendDoubler(F& target, std::string_view applying, std::vector<std::string>& result) {
    for (const auto& c : target.conditions.items()) {
      const ConditionRule* cr = condRule(c);
      if (!cr || !cr->doublesNext || c == applying) continue;
      const std::string name = c;
      target.conditions.erase(name);
      result.push_back(name + " doubles it and is spent");
      return 2;
    }
    return 1;
  }
  void addCondition(F& target, const std::string& name, std::vector<std::string>& result, const std::string& by = "") {
    if (name == "Wither") { placeWither(target, by, result); return; }
    spendDoubler(target, name, result);
    target.conditions.add(name);
    if (opts_.clock) if (const ConditionRule* cr = condRule(name); cr && cr->frames) target.numbUntil = now_ + *cr->frames;
    result.push_back(target.name + ": " + name);
  }
  // Is this input disabled by a condition the actor holds? Returns the condition name.
  std::optional<std::string> disabledBy(const F& f, const Move& m, const std::string& token) const {
    for (const auto& c : f.conditions) {
      const ConditionRule* cr = condRule(c);
      if (!cr) continue;
      for (const auto& d : cr->disables) {
        if (d == m.kind) return c;
        if (d == "limb" && m.kind != "throw") {
          const std::size_t colon = c.find(':');
          const std::string variant = colon == std::string::npos ? "" : c.substr(colon + 1);
          const std::string digits = variant == "arms" ? "12" : variant == "legs" ? "34" : "";
          const std::string last = token.substr(token.rfind('+') == std::string::npos ? 0 : token.rfind('+') + 1);
          if (!digits.empty() && last.find_first_of(digits) != std::string::npos) return c;
        }
      }
    }
    return std::nullopt;
  }
  // Place stacks of `inf` from `src` on `target`, capped; dormant inflicts add dormant stacks.
  void placeStacks(F& src, F& target, const Inflict& inf, Int amount, std::vector<std::string>& result) {
    amount *= spendDoubler(target, inf.label, result);
    Stack& st = target.stacks[inf.key];
    st.by = src.id;
    const Int before = st.n;
    st.n = std::min(inf.max, st.n + amount);
    const Int added = st.n - before;
    if (inf.dormant) st.dormant += added;
    std::string txt = inf.label + " " + std::to_string(st.n);
    if (inf.dormant) txt += st.dormant == st.n ? " (dormant)" : " (" + std::to_string(st.n - st.dormant) + " active)";
    if (added < amount) txt += ", " + std::to_string(amount - added) + " over the cap lost";
    result.push_back(txt);
  }
  // Guard lost outside a block (drains, zones). A drain to 0 is a guard break.
  void loseGuard(F& f, Int amount, std::vector<std::string>& result) {
    if (amount <= 0) return;
    f.guard -= amount;
    if (f.guard <= 0) {
      f.guard = rules_.guardBreakRefill;
      const StateRule* st = rules_.states.find(rules_.guardBreakState);
      f.vulnerable = Vuln{rules_.guardBreakState, st ? st->window : std::nullopt, st ? st->convertible : false, std::nullopt};
      result.push_back(f.name + " guard break → " + rules_.guardBreakState + ", guard refills to " + std::to_string(rules_.guardBreakRefill));
    }
  }
  void applyDrain(F& victim, const Move::Drain& d, Int mult, const std::string& what, std::vector<std::string>& result) {
    if (auto rid = specialResource(victim)) {
      const Int take = std::min(resOr0(victim, *rid), d.resource * mult);
      victim.res[*rid] = resOr0(victim, *rid) - take;
      clampRes(victim, *rid);
      result.push_back(what + ": " + victim.name + " −" + std::to_string(take) + " " + *rid);
    } else {
      const Int take = victim.kit->guardMax * d.guardPercent * mult / 100;
      result.push_back(what + ": " + victim.name + " guard −" + std::to_string(take));
      loseGuard(victim, take, result);
    }
  }
  // An input whiffed (or an empty slot, or a disabled input). A cited input whiffing again is Indicted.
  void recordWhiff(F& f, const std::string& token, const Loc& loc, std::vector<std::string>& result) {
    if (f.citation && f.citation->input == token) {
      const F* by = fighter(f.citation->by);
      const Citation* c = by && by->kit->citation ? &*by->kit->citation : nullptr;
      bool live = true;
      if (opts_.clock && c) live = now_ - f.citation->at <= c->frames;
      else if (c) warnOnce("citation-untimed", IssueCode::UNTIMED, loc, "The Citation lasts " + std::to_string(c->frames) + "f, but steps carry no frame timing, so whether a whiff is inside the mark isn't checked.");
      if (live && c) {
        Int amount = c->amount;
        const bool other = distinctConditions(f) - (f.indicted.empty() ? 0 : 1) > 0;
        std::string why;
        if (c->doubledIfConditioned && other) { amount *= 2; why = ", doubled (Σφάλμα: already holds a condition)"; }
        amount *= spendDoubler(f, "Indicted", result);
        f.indicted[token] += amount;
        f.conditions.add("Indicted");
        result.push_back(f.name + "'s " + token + " Indicted ×" + std::to_string(*f.indicted.find(token)) + why);
      }
    }
    f.lastWhiff = token;
  }
  // Εξάντληση: an exchange between a noRest fighter and an opponent counts toward denying rest.
  void countExchange(F& a, F& b, std::vector<std::string>& result) {
    auto one = [&](F& src, F& other) {
      if (!src.kit->noRest || src.group == other.group) return;
      if (other.noRest) return;
      if (++other.exchangesNoMove >= src.kit->noRest->exchanges) {
        other.noRest = src.kit->noRest->name;
        result.push_back(src.kit->noRest->name + ": " + other.name + " can't rest");
      }
    };
    one(a, b); one(b, a);
  }
  void moved(F& f, std::vector<std::string>& result) {
    f.exchangesNoMove = 0;
    endStates(f, result, [](const KitState& st) { return st.endsOnMovement; }, " ends (moved)");
    if (f.noRest) { result.push_back(*f.noRest + " clears"); f.noRest.reset(); }
  }
  void wantCheck(F& f, std::vector<std::string>& out) {
    for (const auto& c : f.conditions.items()) {
      const ConditionRule* cr = condRule(c);
      if (cr && cr->clearsWhenFull && !hasDeficit(f)) { const std::string n = c; f.conditions.erase(n); out.push_back(f.name + "'s " + n + " clears (refilled)"); return; }
    }
  }
  static bool targetedEffects(const Move& m) {
    for (const auto& e : m.effects)
      if (startsWith(e, "activate:") || e == "cite" || startsWith(e, "apply:") || startsWith(e, "zone:")) return true;
    return false;
  }
  // Moves with no hitbox that act on a target: Ponos's trigger, the Citation, Need State, Public Verdict, Κενό.
  // One that finds nothing to act on is a whiff (Combat State System → Exhaustion).
  void stateEffects(F& actor, const Move& move, const std::string& token, const Step& step, const Loc& loc, std::vector<std::string>& result) {
    const std::vector<F*> tgts = targetsOf(actor, step, loc);
    if (tgts.empty()) return;
    F& t = *tgts.front();
    t.present = true;
    stepBusy_ = true;
    effort(actor);
    bool acted = false;
    std::string nothing;
    for (const auto& e : move.effects) {
      if (startsWith(e, "activate:")) {
        const std::string key = e.substr(9);
        Stack* st = t.stacks.find(key);
        const Inflict* inf = inflictOf(&actor, key);
        if (st && st->by == actor.id && st->dormant > 0) {
          st->dormant = 0;
          acted = true;
          result.push_back(token + ": " + (inf ? inf->label : key) + " " + std::to_string(st->n) + " active on " + t.name +
                           (inf && inf->startupPerStack ? " (+" + std::to_string(st->n * inf->startupPerStack) + "f startup)" : ""));
        } else nothing = t.name + " has no dormant " + (inf ? inf->label : key);
      } else if (e == "cite") {
        if (t.lastWhiff) {
          t.citation = CitationMark{*t.lastWhiff, actor.id, now_};
          acted = true;
          result.push_back(token + ": Citation marks " + t.name + "'s " + *t.lastWhiff +
                           (actor.kit->citation ? " (" + std::to_string(actor.kit->citation->frames) + "f)" : ""));
        } else nothing = t.name + " hasn't whiffed anything to cite";
      } else if (startsWith(e, "apply:")) {
        const std::string cond = e.substr(6);
        const ConditionRule* cr = condRule(cond);
        if (cr && cr->placedOn && *cr->placedOn == "deficit" && !hasDeficit(t)) nothing = t.name + " has no deficit";
        else if (cr && cr->needsConditions && distinctConditions(t) < cr->needsConditions)
          nothing = t.name + " holds " + std::to_string(distinctConditions(t)) + " distinct condition(s), needs " + std::to_string(cr->needsConditions);
        else if (t.conditions.has(cond)) { acted = true; result.push_back(t.name + " already holds " + cond); }
        else { addCondition(t, cond, result); acted = true; }
      } else if (startsWith(e, "zone:")) {
        const std::string zid = e.substr(5);
        const Zone* z = actor.kit->zones.find(zid);
        if (!z) { err(IssueCode::RULE_UNDEFINED, loc, actor.kit->character + " has no zone \"" + zid + "\"."); continue; }
        t.zones.erase(std::remove_if(t.zones.begin(), t.zones.end(), [&](const ZoneIn& x) { return x.id == zid && x.by == actor.id; }), t.zones.end());
        t.zones.push_back(ZoneIn{zid, actor.id, z->name, now_ + z->frames, z->guardPercentPerSecond, 0});
        acted = true;
        result.push_back(z->name + " placed on " + t.name + " (" + std::to_string(z->widths) + " widths, " + std::to_string(z->frames) + "f, guard −" +
                         std::to_string(z->guardPercentPerSecond) + "%/s inside)");
        if (!opts_.clock) warnOnce("zone-untimed", IssueCode::UNTIMED, loc, z->name + " drains guard per second, but steps carry no frame timing: the drain comes from zoneTick events.");
      }
    }
    if (!acted) {
      addExh(actor, rules_.exhaustion.whiff);
      collapseCheck(actor);
      result.push_back(token + " finds nothing (" + nothing + "): whiff");
      actor.lastWhiff = token;
    }
  }

  static void koFighter(F& f, std::string where) {
    f.ko = true;
    f.koAt = std::move(where);
    f.vulnerable.reset();
  }

  // ---------- arena ----------
  enum class CrackResult { None, Crack, Crater };
  CrackResult crack(const std::optional<std::string>& sectionId, const Loc& loc, const std::string& why) {
    if (!truthy(sectionId)) {
      err(IssueCode::ARENA_CONTRADICTION, loc, why + " needs a floor section (env.section), and none is named.");
      return CrackResult::None;
    }
    Section* s = arena_.sections.find(*sectionId);
    if (!s) {
      err(IssueCode::ARENA_CONTRADICTION, loc, why + " on floor section \"" + *sectionId + "\", which doesn't exist in this arena.");
      return CrackResult::None;
    }
    const Stratum* st = stratum(s->layer);
    if (!st) {
      err(IssueCode::ARENA_CONTRADICTION, loc, "Section " + *sectionId + " is on layer " + std::to_string(s->layer) + ", which has no stratum defined.");
      return CrackResult::None;
    }
    s->cracks += 1;
    if (s->cracks < st->crackLimit) return CrackResult::Crack;
    const Stratum* next = stratum(s->layer + 1);
    if (!next) {
      err(IssueCode::ARENA_CONTRADICTION, loc, "Section " + *sectionId + " breaks through layer " + std::to_string(s->layer) + ", but no layer is defined below it.");
      return CrackResult::None;
    }
    s->state = "crater";
    s->layer = next->layer;
    s->cracks = 0;
    std::vector<std::string> lips;
    if (s->lip.kind == Lip::Kind::List) lips = s->lip.list;
    else if (s->lip.kind == Lip::Kind::ByLayer && s->lip.byLayer.find(std::to_string(s->layer))) lips = *s->lip.byLayer.find(std::to_string(s->layer));
    else lips = {*sectionId + "-lip"};
    for (const auto& w : lips) if (!arena_.walls.find(w)) arena_.walls.set(w, Wall{});
    return CrackResult::Crater;
  }
  enum class WallResult { None, Splat, Break };
  WallResult wallHit(const std::string& wallId, const Loc& loc) {
    Wall* w = arena_.walls.find(wallId);
    if (!w) {
      err(IssueCode::ARENA_CONTRADICTION, loc, "Wall \"" + wallId + "\" doesn't exist at this point in the fight.");
      return WallResult::None;
    }
    if (w->state == "broken") {
      err(IssueCode::ARENA_CONTRADICTION, loc, "Wall \"" + wallId + "\" is already broken and can't be used again this round.");
      return WallResult::None;
    }
    if (w->state == "intact") { w->state = "marked"; return WallResult::Splat; }
    w->state = "broken";
    return WallResult::Break;
  }
  void checkArenaClaims(const std::optional<ArenaClaims>& claims, const Loc& loc) {
    if (!claims || !opts_.checkClaims) return;
    for (const auto& [id, claim] : *claims) {
      const Section* s = arena_.sections.find(id);
      const Wall* w = s ? nullptr : arena_.walls.find(id);
      if (!s && !w) {
        err(IssueCode::ARENA_CONTRADICTION, loc, "Claims arena element \"" + id + "\", which doesn't exist.");
        continue;
      }
      for (const auto& [k, v] : claim) {
        JsVal a;
        if (s) {
          if (k == "layer") a = num(s->layer);
          else if (k == "cracks") a = num(s->cracks);
          else if (k == "state") a = str(s->state.value_or("intact"));
          else if (k == "lip" && s->lip.kind != Lip::Kind::None) {
            Value o; o.kind = Value::Kind::Other;
            o.text = s->lip.kind == Lip::Kind::List ? join(s->lip.list, ",") : "[object Object]";
            a = o;
          }
        } else if (k == "state") a = str(w->state);
        if (!a && k == "state") a = str("intact");
        if (!strictEq(a, v))
          err(IssueCode::ARENA_CONTRADICTION, loc, "Arena " + id + "." + k + ": claimed " + jsString(v) + ", computed " + jsString(a) + ".");
      }
    }
  }

  // ---------- events ----------
  void applyEvents(const std::vector<FightEvent>& events, const Loc& loc, std::vector<std::string>& result) {
    for (const auto& ev : events) {
      if (ev.type == "crack") crack(ev.section, loc, "Arena event (crack)");
      else if (ev.type == "wall") {
        if (!truthy(ev.wall)) continue;
        Wall* w = arena_.walls.find(*ev.wall);
        if (!w) err(IssueCode::ARENA_CONTRADICTION, loc, "Arena event on wall \"" + *ev.wall + "\", which doesn't exist.");
        else if (truthy(ev.wallState)) w->state = *ev.wallState;
      } else if (ev.type == "ko") {
        std::vector<std::string> names;
        for (const auto& id : ev.fighters) {
          F* f = fighter(id);
          if (!f) { err(IssueCode::REQUIREMENT_UNMET, loc, "KO event names \"" + id + "\", who isn't in this fight."); continue; }
          if (!f->ko) { koFighter(*f, "#" + stepOrUndefined(loc)); names.push_back(f->name); }
        }
        const std::string extra = ev.extra && *ev.extra != 0 ? " and " + std::to_string(*ev.extra) + " more" : "";
        result.push_back(join(names, ", ") + extra + " out");
        warn(IssueCode::RULE_UNDEFINED, loc, "Accepted as written, not computed: " + ev.reason);
      } else if (ev.type == "set") {
        F* f = fighter(ev.fighter);
        if (!f) { err(IssueCode::REQUIREMENT_UNMET, loc, "Set event names \"" + ev.fighter + "\", who isn't in this fight."); continue; }
        applySets(*f, ev.values);
        std::vector<std::string> parts;
        for (const auto& [k, v] : ev.values) parts.push_back(k + " " + std::to_string(v));
        result.push_back(f->name + ": " + join(parts, ", "));
        warn(IssueCode::RULE_UNDEFINED, loc, "Set by the choreography, not computed: " + ev.reason);
      } else if (ev.type == "exitState") {
        F* f = fighter(ev.fighter);
        if (f && f->inStates.erase(ev.state)) result.push_back(f->name + " leaves " + stateName(*f, ev.state));
        else err(IssueCode::REQUIREMENT_UNMET, loc, (f ? f->name : ev.fighter) + " isn't in " + ev.state + ".");
      } else if (ev.type == "tier") {
        if (F* f = fighter(ev.fighter)) { f->tier = ev.tier; result.push_back(f->name + " → Tier " + std::to_string(ev.tier)); }
      } else if (ev.type == "note") {
        result.push_back(ev.reason);
      } else if (ev.type == "stepOnSeed") {
        if (F* f = fighter(ev.fighter)) stepOnSeed(*f, result, true);
      } else if (ev.type == "zoneTick") {
        // Untimed only: the choreography says how much guard a zone took this beat. The clock computes it instead.
        F* f = fighter(ev.fighter);
        if (!f) { err(IssueCode::REQUIREMENT_UNMET, loc, "Zone tick names \"" + ev.fighter + "\", who isn't in this fight."); continue; }
        if (f->zones.empty()) { err(IssueCode::REQUIREMENT_UNMET, loc, f->name + " takes a zone tick but isn't in a zone."); continue; }
        if (opts_.clock) { result.push_back("zone tick (computed by the clock)"); continue; }
        result.push_back(f->zones.front().name + " tick: " + f->name + " guard −" + std::to_string(ev.amount.value_or(0)));
        loseGuard(*f, ev.amount.value_or(0), result);
      }
    }
  }
  void applySets(F& f, const OrderedMap<Int>& values) const {
    for (const auto& [k, v] : values) {
      if (k == "health") { f.health = v; if (v > 0) { f.ko = false; f.koAt.reset(); f.bodiless = false; } }
      else if (k == "guard") f.guard = v;
      else if (k == "exhaustion") { f.exhaustion = v; updateStage(f); }
      else if (k == "tier") f.tier = v;
      else if (Stack* s = f.stacks.find(k)) s->n = v;
      else f.res[k] = v;
    }
    f.vulnerable.reset();
    f.adv.reset();
    f.advVs = {};
  }

  // ---------- claims ----------
  bool anyKitInflicts(std::string_view k) const {
    for (const auto& [id, f] : fighters_)
      for (const auto& i : f.kit->inflicts) if (i.key == k) return true;
    return false;
  }
  void checkClaims(const std::optional<Claims>& claims, const Loc& loc, const std::string& what) {
    if (!claims || !opts_.checkClaims) return;
    for (const auto& [fid, claim] : *claims) {
      F* fp = fighter(fid);
      if (!fp) { err(IssueCode::LEDGER_MISMATCH, loc, what + " names \"" + fid + "\", who isn't in this fight."); continue; }
      F& f = *fp;
      for (const auto& [k, v] : claim) {
        JsVal actual;
        if (k == "health") actual = num(f.health);
        else if (k == "guard") actual = num(f.guard);
        else if (k == "exhaustion") actual = num(f.exhaustion);
        else if (k == "tier") actual = num(f.tier);
        else if (k == "ko") actual = boolean(f.ko);
        else if (k == "seeds") actual = num(static_cast<Int>(f.seeds.size()));
        else if (k == "pinned") actual = boolean(f.pin.has_value());
        else if (k == "inState") {
          if (!f.inStates.has(jsString(v))) {
            const std::string cur = join(f.inStates.items(), ", ");
            err(IssueCode::LEDGER_MISMATCH, loc, what + ": " + f.name + " should be in " + jsString(v) + "; computed: " + (cur.empty() ? "no state" : cur) + ".");
          }
          continue;
        } else if (k == "condition") {
          if (!f.conditions.has(jsString(v))) {
            const std::string cur = join(f.conditions.items(), ", ");
            err(IssueCode::LEDGER_MISMATCH, loc, what + ": " + f.name + " should be " + jsString(v) + "; computed conditions: " + (cur.empty() ? "none" : cur) + ".");
          }
          continue;
        } else if (k == "state") {
          if (f.ko && f.kit->koByHits) actual = str(f.kit->koByHits->label.value_or("KO"));
          else if (f.vulnerable) actual = str(f.vulnerable->state);
          else actual = f.ko ? str("KO") : null();
        } else if (k == "indicted") {
          Int n = 0;
          for (const auto& [in, c] : f.indicted) n += c;
          actual = num(n);
        } else if (f.res.contains(k)) actual = num(*f.res.find(k));
        else if (k.size() > 6 && k.substr(k.size() - 6) == "Active" && anyKitInflicts(k.substr(0, k.size() - 6))) {
          const Stack* s = f.stacks.find(k.substr(0, k.size() - 6));
          actual = num(s ? s->n - s->dormant : 0);
        }
        else if (anyKitInflicts(k)) { const Stack* s = f.stacks.find(k); actual = num(s ? s->n : 0); }
        else { err(IssueCode::LEDGER_MISMATCH, loc, what + ": " + f.name + " has no resource \"" + k + "\"."); continue; }
        if (!strictEq(actual, v)) {
          const KitState* draining = nullptr;
          for (const auto& sid : f.inStates) {
            const KitState* st = f.kit->states.find(sid);
            if (st && st->drainPerSecond && st->drainPerSecond->resource == k) { draining = st; break; }
          }
          if (draining && !opts_.clock) {
            warn(IssueCode::UNTIMED, loc, what + ": " + f.name + " " + k + " claimed " + jsString(v) + ", computed " + jsString(actual) + " before " + draining->name + "'s untimed drain. Can't check.");
          } else {
            err(IssueCode::LEDGER_MISMATCH, loc, what + ": " + f.name + " " + k + " claimed " + jsString(v) + ", computed " + jsString(actual) + ".");
          }
        }
      }
    }
  }

  // ---------- space ----------
  struct RangeGate { bool reachable = false; std::string text; };

  // After a carry splats the target, can the attacker reach them inside the wall-splat window?
  // The carry leaves a gap of carry × 1 width; the attacker closes (gap − reach extension) by walking
  // or dashing, then needs the startup of their fastest usable strike. Spent uses the shorter dash.
  std::optional<RangeGate> carryRangeGate(F& att, Fixed carryWidths, std::optional<Int> window, const Loc& loc) {
    if (!window) return std::nullopt;
    const MovementBaseline& mb = rules_.movementBaseline;
    const Int gap = roundHalfUp(carryWidths.raw * mb.mmPerWidth, Fixed::kScale);
    const bool spent = att.conditions.has("Spent");
    std::optional<Int> bestTotal, bestCover, bestStartup, bestNeed;
    std::string bestInput;
    for (const Move& m : att.kit->moves) {
      if (m.kind != "strike" || m.tier > att.tier) continue;
      bool ok = true;
      for (const auto& r : m.requirements) if (reqFailure(r, att)) ok = false;
      if (!ok) continue;
      const StartupInfo su = startupOf(m, att);
      if (!su.total) continue;
      const Int ext = m.input.find('2') != std::string::npos ? att.move.heavyExtension : att.move.lightExtension;
      const Int need = std::max<Int>(0, gap - ext);
      const Int cover = framesToCover(att.move, need, spent);
      const Int total = cover + *su.total;
      if (!bestTotal || total < *bestTotal) { bestTotal = total; bestCover = cover; bestStartup = su.total; bestNeed = need; bestInput = m.input; }
    }
    if (!bestTotal) return std::nullopt;
    if (rules_.movementProvisional || !att.kit->movement.provisional.empty())
      warnOnce("prov-reach", IssueCode::PROVISIONAL, loc, "Wall-splat reach after a carry is computed from provisional movement numbers (Space & Movement Baselines).");
    RangeGate g;
    g.reachable = *bestTotal <= *window;
    const std::string how = *bestNeed == 0 ? "already in reach" : "closes " + std::to_string(*bestNeed) + " mm in " + std::to_string(*bestCover) + "f";
    g.text = std::string(g.reachable ? "in range" : "out of range") + " (" + how + ", then " + bestInput + " at " + std::to_string(*bestStartup) + "f: " +
             std::to_string(*bestTotal) + "f " + (g.reachable ? "≤" : ">") + " " + std::to_string(*window) + "f)";
    return g;
  }

  // ---------- clock ----------
  // Frames an attack takes from its first frame until the attacker can act again.
  Int attackFrames(const Attack& a, Outcome outcome, const Loc& loc) {
    const Move& m = *a.move;
    std::optional<Int> rec = outcome == Outcome::Whiff && m.whiffRecovery ? m.whiffRecovery : m.recovery;
    if (!rec) {
      if (const Int* d = rules_.clock.recovery.find(m.kind)) rec = *d;
      else warnOnce("clock-rec-" + m.kind, IssueCode::RULE_UNDEFINED, loc, "The clock has no recovery default for " + m.kind + " moves (treated as 0).");
    }
    return a.startup.value_or(0) + rules_.clock.activeFrames + rec.value_or(0) + a.stageRecovery;
  }
  Int movementFrames(const Movement& mv, const std::string& token, const F& f, const Loc& loc) {
    if (mv.landing) return f.landingDue.value_or(0);
    if (mv.framesFrom == "forwardDash") return f.conditions.has("Spent") ? f.move.spentForwardDash.frames : f.move.forwardDash.frames;
    if (mv.framesFrom == "backDash") return f.move.backDash.frames;
    if (mv.framesFrom == "sidestep") return f.move.sidestep.frames;
    if (mv.frames) return *mv.frames;
    warnOnce("clock-tok-" + token, IssueCode::RULE_UNDEFINED, loc, "The clock has no length for \"" + token + "\" (treated as 0f).");
    return 0;
  }
  static bool windedOrWorse(const F& f) { return f.conditions.has("Winded") || f.conditions.has("Spent") || f.conditions.has("Collapse"); }

  // Advance the clock one frame at a time, applying every time-based rule. Integer only:
  // a "per second" rate adds rate to an accumulator each frame and pays out a point per 60.
  void tick(Int frames, std::vector<std::string>& notes) {
    if (frames <= 0) return;
    struct Before { Int guard, exh; OrderedMap<Int> res; OrderedSet states; };
    OrderedMap<Before> before;
    for (const auto& [id, f] : fighters_) before.set(id, Before{f.guard, f.exhaustion, f.res, f.inStates});
    const auto& ex = rules_.exhaustion;
    for (Int i = 0; i < frames; ++i) {
      ++now_;
      for (auto& [id, f] : fighters_) {
        if (f.ko) continue;
        if (f.kit->cycle) {
          const Cycle& c = *f.kit->cycle;
          for (std::size_t k = 0; k < f.seeds.size();) {
            const Int age = now_ - f.seeds[k].at;
            if (f.seeds[k].body && age >= c.bodyFrames) { burst(f, k, notes); continue; }
            if (!f.seeds[k].body && age >= c.floorFrames) { f.seeds.erase(f.seeds.begin() + static_cast<std::ptrdiff_t>(k)); notes.push_back("a floor seed withers (" + std::to_string(c.floorFrames) + "f)"); continue; }
            ++k;
          }
        }
        if (f.wither) {
          const ConditionRule* cr = condRule("Wither");
          f.wither->acc += f.wither->n * (cr ? cr->healthPerSecond : 0);
          Int lost = 0;
          while (f.wither->acc >= 60) { f.wither->acc -= 60; ++lost; }
          const bool over = now_ >= f.wither->until;
          if (over) { f.wither.reset(); f.conditions.erase("Wither"); notes.push_back(f.name + "'s Wither wears off"); }
          if (lost) { notes.push_back(f.name + " −" + std::to_string(lost) + " (Wither)"); hurt(f, lost, notes); }
          if (f.ko || f.bodiless) continue;
        }
        if (f.haltedUntil) {
          if (now_ < *f.haltedUntil) continue;
          f.haltedUntil.reset();
          f.exhaustion = rules_.clock.collapseReturnsTo;
          f.lastEffort = now_;
          updateStage(f);
          notes.push_back(f.name + " gets up from Collapse");
        }
        const bool paused = rules_.clock.neutralOnly && !carryNeutral_;
        // Exhaustion rest: restFrames with no attack, block or dash, then restDrainPerSecond.
        if (paused) {
        } else if (f.noRest) {
          f.restAcc = 0;  // Εξάντληση: no rest near Ponos
        } else if (f.exhaustion > 0 && now_ - f.lastEffort > ex.restFrames) {
          f.restAcc += ex.restDrainPerSecond;
          while (f.restAcc >= 60 && f.exhaustion > 0) { f.restAcc -= 60; --f.exhaustion; }
          updateStage(f);
        } else f.restAcc = 0;
        // Guard regen: after afterFrames without blocking, perSecond; Winded (or worse) halves it.
        if (paused) {
        } else if (rules_.guardRegenPerSecond && f.guard < f.kit->guardMax && !f.conditions.has("Wither") &&
            now_ - f.lastBlock > rules_.guardRegenAfterFrames.value_or(0)) {
          f.guardAcc += windedOrWorse(f) ? *rules_.guardRegenPerSecond : 2 * *rules_.guardRegenPerSecond;
          while (f.guardAcc >= 120 && f.guard < f.kit->guardMax) { f.guardAcc -= 120; ++f.guard; }
        } else f.guardAcc = 0;
        // Resource decay: the first step at afterFrames without contact, then every everyFrames.
        for (const auto& [rid, def] : f.resDefs) {
          if (!def.decay || def.decay->everyFrames <= 0 || (def.minTier && f.tier < *def.minTier)) continue;
          const Int since = now_ - f.lastContact;
          if (since >= def.decay->afterFrames && (since - def.decay->afterFrames) % def.decay->everyFrames == 0) {
            f.res[rid] = resOr0(f, rid) + def.decay->amount;
            clampRes(f, rid);
          }
        }
        // State drains (Seal: gauge per second), and the state ends when its resource runs out.
        std::vector<std::string> ended;
        for (const auto& sid : f.inStates) {
          const KitState* st = f.kit->states.find(sid);
          if (st && st->maxFrames) if (const Int* since = f.stateSince.find(sid); since && now_ - *since >= *st->maxFrames) { ended.push_back(sid); continue; }
          if (st && st->exhaustionPerSecond && !paused) {
            Int& acc = f.drainAcc[sid];
            acc += *st->exhaustionPerSecond;
            while (acc >= 60) { acc -= 60; f.exhaustion += 1; }
            f.lastEffort = now_;  // holding a stance is effort: no Exhaustion rest while in it
            updateStage(f);
          }
          if (!st || !st->drainPerSecond) continue;
          const std::string& rid = st->drainPerSecond->resource;
          Int& acc = f.drainAcc[sid];
          acc += st->drainPerSecond->amount;
          while (acc >= 60) { acc -= 60; f.res[rid] = resOr0(f, rid) - 1; clampRes(f, rid); }
          const bool below = st->exitBelow ? resOr0(f, st->exitBelow->resource) < st->exitBelow->amount : resOr0(f, rid) <= 0;
          if (below) ended.push_back(sid);
        }
        for (const auto& sid : ended) { f.inStates.erase(sid); f.drainAcc.erase(sid); f.stateSince.erase(sid); notes.push_back(stateName(f, sid) + " ends"); }
        // §6a timers: zones drain guard (% of max per second), marks and conditions expire.
        for (auto& z : f.zones) {
          z.acc += z.percent * f.kit->guardMax;
          while (z.acc >= 6000) { z.acc -= 6000; std::vector<std::string> gb; loseGuard(f, 1, gb); notes.insert(notes.end(), gb.begin(), gb.end()); }
        }
        const auto zoneEnds = std::remove_if(f.zones.begin(), f.zones.end(), [&](const ZoneIn& z) { return now_ >= z.until; });
        for (auto it = zoneEnds; it != f.zones.end(); ++it) notes.push_back(it->name + " on " + f.name + " ends");
        f.zones.erase(zoneEnds, f.zones.end());
        if (f.citation) if (const F* by = fighters_.find(f.citation->by); by && by->kit->citation && now_ - f.citation->at > by->kit->citation->frames) {
          notes.push_back("Citation on " + f.name + "'s " + f.citation->input + " expires");
          f.citation.reset();
        }
        for (auto& [key, st] : f.stacks) {
          const Inflict* inf = inflictOf(fighters_.find(st.by), key);
          if (inf && inf->dormantClearFrames && st.dormant > 0 && now_ - f.lastHit >= *inf->dormantClearFrames) {
            notes.push_back(std::to_string(st.dormant) + " dormant " + inf->label + " on " + f.name + " clears");
            st.n -= st.dormant; st.dormant = 0;
          }
        }
        if (f.numbUntil && now_ >= *f.numbUntil) {
          for (const auto& c : f.conditions.items()) if (const ConditionRule* cr = condRule(c); cr && cr->frames) { const std::string n = c; f.conditions.erase(n); notes.push_back(f.name + "'s " + n + " wears off"); break; }
          f.numbUntil.reset();
        }
        wantCheck(f, notes);
      }
    }
    std::vector<std::string> parts;
    auto delta = [](Int d) { return d > 0 ? "+" + std::to_string(d) : "−" + std::to_string(-d); };
    for (const auto& [id, f] : fighters_) {
      const Before& b = *before.find(id);
      std::vector<std::string> mine;
      if (f.guard != b.guard) mine.push_back("guard " + delta(f.guard - b.guard));
      if (f.exhaustion != b.exh) mine.push_back("Exhaustion " + delta(f.exhaustion - b.exh));
      for (const auto& [rid, v] : f.res) {
        const Int* was = b.res.find(rid);
        if (was && *was != v) mine.push_back(rid + " " + delta(v - *was));
      }
      if (!mine.empty()) parts.push_back(f.name + " " + join(mine, ", "));
    }
    if (!parts.empty()) notes.insert(notes.begin(), "after " + std::to_string(frames) + "f: " + join(parts, "; "));
  }
  void effort(F& f) { f.effortMark = true; }
  // Marks set during a step take effect when it ends: rest, regen and decay count from the end of
  // the effort, not its first frame.
  void settleMarks(Int stepFrames) {
    const Int end = now_ + stepFrames;
    for (auto& [id, f] : fighters_) {
      if (f.effortMark) { f.lastEffort = end; f.restAcc = 0; }
      if (f.blockMark) { f.lastBlock = end; f.guardAcc = 0; }
      if (f.contactMark) f.lastContact = end;
      if (f.hitMark) f.lastHit = end;
      f.effortMark = f.blockMark = f.contactMark = f.hitMark = false;
    }
  }
  void collapseCheck(F& f) {
    if (opts_.clock && rules_.clock.haltedFrames && f.exhaustion >= 100 && !f.haltedUntil) f.haltedUntil = now_ + rules_.clock.haltedFrames;
  }

  // Μίμησις: copy `src`'s move `input` into `holder`'s slot, if it is storable (no throws, no R1 moves,
  // nothing that needs a state the holder doesn't have). Returns a note, or nothing.
  std::optional<std::string> storeMove(F& holder, const F& src, const std::string& input) {
    if (!holder.kit->mimesis) return std::nullopt;
    const Move* m = nullptr;
    for (const auto& x : src.kit->moves)
      if (x.input == input && x.tier <= src.tier) { m = &x; break; }
    if (!m || m->kind == "throw" || m->kind == "state" || m->kind == "movement" || startsWith(m->input, "R1")) return std::nullopt;
    for (const auto& r : m->requirements)
      if (r.type == Requirement::Type::Airborne || r.type == Requirement::Type::InState || r.type == Requirement::Type::AfterHit ||
          r.type == Requirement::Type::AfterPerfectGuard || r.type == Requirement::Type::Bodiless) return std::nullopt;
    Move copy = *m;
    copy.tier = 0;
    copy.requirements.clear();
    copy.cost = {};
    copy.name = src.kit->character + "'s " + input + " (Μίμησις)";
    const Int pen = holder.kit->mimesis->startupPenalty;
    if (copy.startup.kind == Startup::Kind::Number) copy.startup.value += pen;
    else if (copy.startup.kind == Startup::Kind::Split) { if (copy.startup.ground) *copy.startup.ground += pen; if (copy.startup.air) *copy.startup.air += pen; }
    holder.stored = copy;
    holder.storedFrom = src.kit->character + " " + input;
    return "stores " + src.kit->character + "'s " + input;
  }

  // ---------- outcomes ----------
  // A parry catches a strike (Jacob, 2026-12-21) that reaches the parrier, from no farther than its
  // catch range (unset: any distance), no sooner than the parry can be up (its startup plus the
  // frames its user is minus), and that its `catches` filter covers.
  void parryChecks(const Attack& mine, const Attack& theirs, const F& parrier, Int behind, const Loc& loc) {
    const Move& pm = *mine.move;
    const Move& sm = *theirs.move;
    if (sm.kind != "strike") err(IssueCode::REQUIREMENT_UNMET, loc, mine.token + " can't parry " + theirs.token + ": a parry catches strikes only.");
    if (mine.startup && theirs.startup) {
      const Int mineBehind = mine.advAtStart && *mine.advAtStart < 0 ? -*mine.advAtStart : 0;
      const Int up = *mine.startup + mineBehind, lands = *theirs.startup + behind;
      // A written parry is timed: the parrier presses it so its window meets the strike. The only
      // timing error is a parry that can't be up in time (catchWindow matters to the AI's blind guess).
      if (lands < up)
        err(IssueCode::REQUIREMENT_UNMET, loc, mine.token + " (up on frame " + std::to_string(up) + ") can't parry " + theirs.token + ": it lands first, on frame " + std::to_string(lands) + ".");
    }
    if (distanceOn() && theirs.attacker != &parrier) {
      const Int g = gap(*theirs.attacker, parrier), r = reachOf(*theirs.attacker, sm, theirs.token);
      if (g > r)
        err(IssueCode::REQUIREMENT_UNMET, loc, mine.token + " can't parry " + theirs.token + ": it falls short (the gap is " + std::to_string(g) + " mm and its reach is " +
                                                   std::to_string(r) + " mm), so there's nothing to catch.");
      else if (pm.catchRange && g > *pm.catchRange)
        err(IssueCode::REQUIREMENT_UNMET, loc, mine.token + " can't parry " + theirs.token + ": it's thrown from " + std::to_string(g) + " mm, beyond the parry's " +
                                                   std::to_string(*pm.catchRange) + " mm catch range.");
    }
    const ParryCatch c = parryCatches(pm, sm);
    if (!c.caught) err(IssueCode::REQUIREMENT_UNMET, loc, mine.token + " can't parry " + theirs.token + ": " + c.why + ".");
    else if (!c.why.empty()) warnOnce("parry-untagged-" + sm.input, IssueCode::RULE_UNDEFINED, loc, theirs.token + " " + c.why + "; " + mine.token + " catches it (provisional).");
  }

  // ---------- seasons and seeds ----------
  const Season* seasonOf(const F& f) const {
    if (!f.kit->cycle) return nullptr;
    for (const auto& s : f.kit->cycle->seasons) if (f.inStates.has(s.id)) return &s;
    return nullptr;
  }
  const Season* nextSeason(const F& f) const {
    const Season* cur = seasonOf(f);
    if (!cur) return nullptr;
    std::vector<const Season*> open;
    for (const auto& s : f.kit->cycle->seasons) if (s.minTier <= f.tier) open.push_back(&s);
    for (std::size_t i = 0; i < open.size(); ++i) if (open[i] == cur) return open[(i + 1) % open.size()];
    return nullptr;
  }
  bool canTurn(const F& f) const { return f.kit->cycle && f.guard >= f.kit->cycle->guardCost; }
  // What dies with a body: Wither, a pin, and the seeds planted in it.
  void clearBody(F& f) {
    f.wither.reset();
    f.conditions.erase("Wither");
    f.pin.reset();
    for (auto& [id, o] : fighters_)
      o.seeds.erase(std::remove_if(o.seeds.begin(), o.seeds.end(), [&](const Seed& s) { return s.body && s.on == f.id; }), o.seeds.end());
  }
  // Health lost to something that isn't a hit: a seed, Wither, a state's own drain.
  void hurt(F& f, Int dmg, std::vector<std::string>& out) {
    if (dmg <= 0 || f.ko || f.bodiless || f.kit->koByHits) return;
    f.health = std::max<Int>(0, f.health - dmg);
    if (f.health > 0) return;
    f.vulnerable.reset();
    if (f.kit->respawn && f.tier >= f.kit->respawn->minTier) { f.bodiless = true; out.push_back(f.name + " is bodiless"); }
    else { koFighter(f, "the clock"); out.push_back(f.name + " down"); }
    clearBody(f);
  }
  void placeWither(F& target, const std::string& by, std::vector<std::string>& out) {
    const ConditionRule* cr = condRule("Wither");
    F* src = fighter(by);
    if (!cr || !src || target.bodiless || target.ko) return;
    const Int amount = spendDoubler(target, "Wither", out);
    const Int max = 1;  // one stack through Tier 6
    if (!target.wither) target.wither = WitherOn{};
    WitherOn& w = *target.wither;
    w.by = by;
    w.n = std::min(max, w.n + amount);
    w.until = now_ + cr->lastsFrames;
    target.conditions.add("Wither");
    out.push_back(target.name + ": Wither" + (max > 1 ? " " + std::to_string(w.n) : ""));
  }
  // One of `owner`'s seeds bursts, as the season it is now.
  void burst(F& owner, std::size_t i, std::vector<std::string>& out) {
    const Seed s = owner.seeds[i];
    owner.seeds.erase(owner.seeds.begin() + static_cast<std::ptrdiff_t>(i));
    F* t = fighter(s.on);
    const Season* now = seasonOf(owner);
    if (!t || !now) return;
    if (t->pin == s.serial) { t->pin.reset(); out.push_back(t->name + " is no longer pinned"); }
    const SeedBurst& b = now->burst;
    const std::string what = std::string(s.body ? "body" : "floor") + " seed ";
    if (t->ko || t->bodiless || owner.tier < b.minTier) { out.push_back(what + "withers"); return; }
    if (b.heal || b.guardHeal) {
      const Int h = t->health, g = t->guard;
      t->health = std::min(t->kit->healthMax, h + b.heal);
      t->guard = std::min(t->kit->guardMax, g + b.guardHeal);
      out.push_back(what + "blooms: " + t->name + " +" + std::to_string(t->health - h) + " health, +" + std::to_string(t->guard - g) + " guard");
      return;
    }
    if (!s.body && (t->guarding || stanceWith(*t, &KitState::guarding))) {
      out.push_back(what + "bursts, blocked");
      loseGuard(*t, b.guardDamage, out);
      return;
    }
    out.push_back(what + "bursts on " + t->name + " for " + std::to_string(b.damage));
    hurt(*t, b.damage, out);
  }
  void burstAll(F& owner, bool bodyOnly, const F* on, std::vector<std::string>& out) {
    for (std::size_t i = 0; i < owner.seeds.size();) {
      const Seed& s = owner.seeds[i];
      if ((bodyOnly && !s.body) || (on && s.on != on->id)) { ++i; continue; }
      burst(owner, i, out);
    }
  }
  void plant(F& owner, F& target, bool body, Int at, std::vector<std::string>& out) {
    const Cycle& c = *owner.kit->cycle;
    if (static_cast<Int>(owner.seeds.size()) >= c.seedCap) {
      const Int gone = owner.seeds.front().serial;
      for (auto& [id, f] : fighters_) if (f.pin == gone) f.pin.reset();
      owner.seeds.erase(owner.seeds.begin());
      out.push_back("the oldest seed withers (cap " + std::to_string(c.seedCap) + ")");
    }
    owner.seeds.push_back(Seed{nextSerial_++, body, target.id, at});
    out.push_back(std::string(body ? "body seed in " : "floor seed at the feet of ") + target.name + " (" + std::to_string(owner.seeds.size()) + "/" + std::to_string(c.seedCap) + ")");
  }
  void turnSeason(F& f, const Loc& loc, std::vector<std::string>& out) {
    const Season* cur = seasonOf(f);
    const Season* next = nextSeason(f);
    if (!cur || !next) { err(IssueCode::REQUIREMENT_UNMET, loc, f.name + " has no season to turn."); return; }
    const Cycle& c = *f.kit->cycle;
    if (f.guard < c.guardCost) { err(IssueCode::RESOURCE_BELOW_COST, loc, "A turn costs " + std::to_string(c.guardCost) + " guard; " + f.name + " has " + std::to_string(f.guard) + "."); return; }
    f.guard -= c.guardCost;
    addExh(f, c.exhaustion);
    collapseCheck(f);
    const std::string from = cur->id;
    f.inStates.erase(from);
    f.inStates.add(next->id);
    out.push_back("the season turns: " + stateName(f, from) + " → " + stateName(f, next->id) + " (−" + std::to_string(c.guardCost) + " guard)");
    for (std::size_t i = 0; i < f.seeds.size();) {  // body seeds burst on a turn, except Harvest Claim's
      if (f.seeds[i].body && !f.seeds[i].lasting) burst(f, i, out);
      else ++i;
    }
    if (from == c.dormantIn && f.tier < c.persistTier) {
      for (std::size_t i = 0; i < f.seeds.size();) {
        if (f.seeds[i].body) { ++i; continue; }
        if (!f.seeds[i].left) { burst(f, i, out); continue; }
        f.seeds.erase(f.seeds.begin() + static_cast<std::ptrdiff_t>(i));
        out.push_back("floor seed bursts on empty ground");
      }
    }
    else if (from == c.dormantIn) {
      Int live = 0;
      for (const auto& s : f.seeds) if (!s.body) ++live;
      if (live) out.push_back(std::to_string(live) + " floor seed(s) go live");
    }
  }
  // An opponent's grounded step onto a live seed. No positions: any walk, dash, roll or sidestep by
  // the fighter it was planted under finds one (provisional). A jump or Sky Step doesn't.
  // Setting one off starts its fuse: a step that's clear before it burns down is safe (Jacob, 2026-12-28).
  void stepOnSeed(F& walker, std::vector<std::string>& out, bool forced = false, std::optional<Int> clearAt = std::nullopt) {
    if (walker.airborne && !forced) return;
    for (auto& [id, o] : fighters_) {
      if (o.group == walker.group || !o.kit->cycle || o.tier < o.kit->cycle->persistTier) continue;
      const Season* s = seasonOf(o);
      if (!s || s->id == o.kit->cycle->dormantIn) continue;
      for (std::size_t i = 0; i < o.seeds.size(); ++i) {
        if (o.seeds[i].body || o.seeds[i].on != walker.id) continue;
        if (opts_.clock && now_ - o.seeds[i].at < o.kit->cycle->armFrames) continue;
        if (clearAt && *clearAt <= o.kit->cycle->fuseFrames) {
          o.seeds.erase(o.seeds.begin() + static_cast<std::ptrdiff_t>(i));
          out.push_back("sets off a floor seed and is clear before it bursts");
        } else burst(o, i, out);
        return;
      }
    }
  }
  // Free frames a fighter needs before a grab lands: a sidestep that's clear in time, or a jab that lands first.
  Int grabEscape(const F& f) const {
    Int best = f.move.sidestep.clearFrame.value_or(99);
    const Int slow = stageOf(f).startup.value_or(0);
    for (const Move& m : f.kit->moves) if (m.input == "1" && m.kind == "strike" && m.tier <= f.tier && m.startup.kind == Startup::Kind::Number) best = std::min(best, m.startup.value + slow + 1);
    return best;
  }
  // Frames for a movement to carry the body off the spot it stood on (`clearance` mm). Unset: it never does.
  std::optional<Int> clearFrames(const Movement& mv, const F& f, Int frames) const {
    const Int need = rules_.movementBaseline.clearance;
    if (mv.travel == "lateral" && mv.framesFrom == "sidestep") return f.move.sidestep.clearFrame;
    auto within = [&](Int mm, Int fr) -> std::optional<Int> { if (mm < need || mm <= 0) return std::nullopt; return (need * fr + mm - 1) / mm; };
    if (mv.distance) return within(*mv.distance, frames);
    if (mv.framesFrom == "forwardDash" || mv.framesFrom == "backDash") {
      const BurstMove& b = mv.framesFrom == "backDash" ? f.move.backDash : f.conditions.has("Spent") ? f.move.spentForwardDash : f.move.forwardDash;
      const Int at = b.frameToCover(need);
      return at <= b.frames ? std::optional<Int>(at) : std::nullopt;
    }
    if (mv.travel == "lateral") return within(rules_.movementBaseline.sidestepDistance, frames);
    const Int raw = (mv.travel == "back" ? f.move.walkBack : f.move.walkForward).raw;
    if (raw <= 0) return std::nullopt;
    const Int at = (need * Fixed::kScale + raw - 1) / raw;
    return at <= frames ? std::optional<Int>(at) : std::nullopt;
  }
  void leaveSeeds(const F& walker) {
    for (auto& [id, o] : fighters_) for (auto& s : o.seeds) if (!s.body && s.on == walker.id) s.left = true;
  }
  // The one setup worth doing now, for the AI (provisional policy): plant until the cap, turn when
  // the season has nothing left.
  void setups(F& f, std::vector<MoveOption>& out) {
    const Season* s = seasonOf(f);
    if (!s) return;
    const Int floor = static_cast<Int>(f.seeds.size());
    auto offer = [&](const char* effect) {
      for (const Move& m : f.kit->moves) {
        if (m.kind != "state" || m.tier > f.tier || !m.hasEffect(effect) || m.input.substr(0, 2) == "f+") continue;
        bool ok = true;
        for (const auto& r : m.requirements) if (reqFailure(r, f)) ok = false;
        if (!ok) continue;
        MoveOption o;
        o.input = m.input;
        o.kind = std::string("state:") + effect;
        o.startup = startupOf(m, f).total.value_or(0);
        out.push_back(std::move(o));
        return true;
      }
      return false;
    };
    if (floor < f.kit->cycle->seedCap && offer("plantSeed")) return;
    const bool keep = floor > 0 && s->id != f.kit->cycle->dormantIn;  // a live garden: stay and use it
    if (!keep && f.guard >= f.kit->cycle->guardCost + 10 && canTurn(f)) offer("turnSeason");
  }

  static Int behindOf(const Attack& a) { return std::max<Int>(0, -a.advAtStart.value_or(0)); }
  Int teleport(F& actor, const Move& move, Int startup, const std::string& token, const Step& step, const Loc& loc, std::vector<std::string>& result);
  void checkPresses(const Step& step, Attack& a, const F& target, const Loc& loc);
  void applyOutcome(const Attack& a, Outcome outcome, const Loc& loc, std::vector<std::string>& result, bool fromDefender = false);

  void setVulnerableFromState(F& def, const std::string& state) {
    const StateRule* st = rules_.states.find(state);
    def.vulnerable = Vuln{state, st->window, st->convertible, std::nullopt};
    std::vector<std::string> ignored;
    endStates(def, ignored, [&](const KitState& k) { return std::find(k.endsOnHitStates.begin(), k.endsOnHitStates.end(), state) != k.endsOnHitStates.end(); }, "");
  }
  template <class Pred>
  void endStates(F& f, std::vector<std::string>& result, Pred pred, const char* why) {
    std::vector<std::string> ended;
    for (const auto& sid : f.inStates) if (const KitState* k = f.kit->states.find(sid); k && pred(*k)) ended.push_back(sid);
    for (const auto& sid : ended) {
      f.inStates.erase(sid);
      f.drainAcc.erase(sid);
      f.stateSince.erase(sid);
      if (*why) result.push_back(stateName(f, sid) + why);
    }
  }
  const KitState* stanceWith(const F& f, bool KitState::*field) const {
    for (const auto& sid : f.inStates) if (const KitState* k = f.kit->states.find(sid); k && k->*field) return k;
    return nullptr;
  }
};

// Mashing takes frames off a stagger. A timed block or press is one or the other: a masher can't also land it.
void Validator::checkPresses(const Step& step, Attack& a, const F& target, const Loc& loc) {
  if (!step.mash && !step.overpress && !step.timedBlock && !step.hitPress) return;
  auto no = [&](const std::string& why) { err(IssueCode::REQUIREMENT_UNMET, loc, why); };
  if (!rules_.presses) return no("Mashing and timed presses need rules.presses.");
  const bool staggered = target.vulnerable && target.vulnerable->state == "stagger";
  if (step.mash) {
    if (!staggered) return no(target.name + " can only mash out of a stagger.");
    if (step.timedBlock || step.hitPress) no("A masher can't also time a press.");
    if (a.startup && step.mash > *a.startup) no(std::to_string(step.mash) + " presses don't fit in " + std::to_string(*a.startup) + "f (one a frame counts).");
    if (!a.wasVulnerable->window) return;
    const Int free = std::max<Int>(0, *a.wasVulnerable->window - step.mash * rules_.presses->mashFrames);
    const bool grab = a.move->kind == "throw" || a.move->grab.value_or(false);
    if (step.overpress) {
      if (step.outcome != Outcome::Hit) no(target.name + " is still pressing: they can't block or break this.");
    } else if (grab && a.startup && *a.startup > free) {
      // Out of the stagger, but a grab can't be blocked: it lands unless they had time to move or hit first.
      if (*a.startup - free >= grabEscape(target))
        no(target.name + " recovers with " + std::to_string(*a.startup - free) + "f to spare and gets clear of " + a.token + ".");
    } else a.wasVulnerable->window = free;
    if (grab && step.outcome == Outcome::Broken && a.startup && *a.startup <= free) no(target.name + " is still staggered and can't break " + a.token + ".");
  } else if (step.overpress) no("overpress needs mash.");
  if (step.timedBlock) {
    if (!staggered) no("A timed block only applies to a staggered fighter; use an ordinary block or a Perfect Guard.");
    if (step.outcome != Outcome::Block) no("timedBlock needs the outcome \"block\".");
    if (a.move->kind != "strike") no("A throw can't be blocked, however well it's timed.");
  }
}

void Validator::applyOutcome(const Attack& a, Outcome outcome, const Loc& loc, std::vector<std::string>& result, bool fromDefender) {
  F& att = *a.attacker;
  F& def = *a.target;
  const Move& move = *a.move;
  const auto& ex = rules_.exhaustion;
  const std::string who = fromDefender ? att.name + "'s " : "";
  att.last = LastAct{a.token, outcome};

  const std::string koKey = std::to_string(loc.round) + ":" + def.id;
  if (def.ko && outcome != Outcome::Whiff && outcome != Outcome::Interrupted && !koReported_.count(koKey)) {
    koReported_.insert(koKey);
    const auto& kb = def.kit->koByHits;
    err(IssueCode::REQUIREMENT_UNMET, loc,
        def.name + " was already " + (kb && kb->label ? *kb->label : "KO'd") + " at " + def.koAt.value_or("null") +
            (kb ? " (" + def.kit->character + " rule: " + std::to_string(kb->conversion) + " conversion or " + std::to_string(kb->normal) + " normal hits)" : "") +
            ". The ledger continues as written (reported once per round).");
  }
  if ((outcome == Outcome::Block || outcome == Outcome::PerfectGuard) && move.kind == "throw") {
    err(IssueCode::REQUIREMENT_UNMET, loc, a.token + " is a throw: throws can't be blocked or Perfect Guarded.");
    return;
  }
  if (outcome == Outcome::PerfectGuard && def.conditions.has("Shame")) {
    err(IssueCode::REQUIREMENT_UNMET, loc, def.name + " is under Shame and can't Perfect Guard.");
  }
  if ((outcome == Outcome::Block || outcome == Outcome::PerfectGuard) && a.step->fromBehind) {
    err(IssueCode::REQUIREMENT_UNMET, loc, a.token + " comes from behind " + def.name + ": guard covers the front arc only.");
  }
  if (outcome == Outcome::Hit && move.airTargetOnly && !def.airborne) {
    err(IssueCode::REQUIREMENT_UNMET, loc, a.token + " only connects against an airborne target, and " + def.name + " is grounded.");
  }
  const bool contact = outcome == Outcome::Hit || outcome == Outcome::Block || outcome == Outcome::PerfectGuard || outcome == Outcome::Absorbed ||
                       outcome == Outcome::Broken;
  // Oki (Tekken): a downed fighter can't be thrown, and only ground hits reach them.
  const bool downed = (a.wasVulnerable && a.wasVulnerable->state == "downed") || (def.vulnerable && def.vulnerable->state == "downed");
  if (downed && (outcome == Outcome::Hit || outcome == Outcome::Broken) && !rules_.groundHitInputs.empty()) {
    if (move.kind == "throw") err(IssueCode::REQUIREMENT_UNMET, loc, a.token + " is a throw: a downed fighter can't be thrown.");
    else if (!hitsGrounded(move, a.token)) err(IssueCode::REQUIREMENT_UNMET, loc, a.token + " doesn't hit a downed fighter (ground hits: rules.oki).");
  }
  if (distanceOn() && contact && &att != &def) {
    const Int g = gap(att, def), r = std::max(reachOf(att, move, a.token), a.caughtReach);
    if (g > r)
      err(IssueCode::REQUIREMENT_UNMET, loc, a.token + " can't reach " + def.name + ": the gap is " + std::to_string(g) + " mm and its reach is " + std::to_string(r) + " mm.");
    else if (att.move.pushback > 0 && outcome != Outcome::Absorbed) shift(def, att, g + att.move.pushback, true);  // armour moves through the hit
  }
  // Ταχύτης: a light that touches cancels into a dash. It never cancels on whiff, so a whiff costs what the light's does.
  if (move.onContact && (outcome == Outcome::Hit || outcome == Outcome::Block || outcome == Outcome::PerfectGuard)) {
    addExh(att, move.onContact->exhaustion);
    collapseCheck(att);
    if (distanceOn()) shift(att, def, gap(att, def) - move.onContact->forward);
  }

  if (move.behindOnly && contact && !a.step->fromBehind) err(IssueCode::REQUIREMENT_UNMET, loc, a.token + " only works from behind.");
  if (move.downedOnly && contact && !downed) err(IssueCode::REQUIREMENT_UNMET, loc, a.token + " only hits a downed fighter.");
  // Θερισμός takes every seed in its arc, hit or not. No positions: the arc covers them all (provisional).
  Int harvested = 0;
  if (move.seedBonus && outcome != Outcome::Interrupted && outcome != Outcome::Clash && !att.seeds.empty()) {
    harvested = static_cast<Int>(att.seeds.size());
    for (auto& [id, f] : fighters_) if (f.pin) for (const auto& s : att.seeds) if (f.pin && *f.pin == s.serial) f.pin.reset();
    att.seeds.clear();
    result.push_back(a.token + " takes " + std::to_string(harvested) + " seed(s)");
  }

  const std::optional<Int> blockAdv = move.onBlock ? std::optional<Int>(*move.onBlock - a.recoveryPenalty) : std::nullopt;

  switch (outcome) {
    case Outcome::Clash:
      return;  // resolved in the step (both attacks at once)
    case Outcome::Broken: {
      if (move.kind != "throw") { err(IssueCode::REQUIREMENT_UNMET, loc, a.token + " isn't a throw: only throws can be broken."); return; }
      if (move.unbreakable) { err(IssueCode::REQUIREMENT_UNMET, loc, a.token + " can't be broken."); return; }
      if (!rules_.throwBreak) { err(IssueCode::RULE_UNDEFINED, loc, "Throw breaks are undefined (rules.throwBreak)."); return; }
      const ThrowBreak& tb = *rules_.throwBreak;
      const Int bf = a.step->breakFrame.value_or(tb.neutral);
      if (!a.step->breakFrame) warn(IssueCode::RULE_UNDEFINED, loc, "A break with no breakFrame is taken as frame " + std::to_string(tb.neutral) + " (neutral).");
      if (bf < tb.earliest || bf > tb.latest) {
        err(IssueCode::REQUIREMENT_UNMET, loc, "A break on frame " + std::to_string(bf) + " is outside the window (frames " + std::to_string(tb.earliest) + "–" + std::to_string(tb.latest) + ").");
        return;
      }
      const std::string want = breakButton(move);
      if (tb.mustMatch && a.step->breakInput && *a.step->breakInput != want) {
        err(IssueCode::REQUIREMENT_UNMET, loc, a.token + " breaks with " + want + ", not " + *a.step->breakInput + ".");
        return;
      }
      addExh(att, ex.blocked);
      effort(att);
      collapseCheck(att);
      // A break on the neutral frame is 0/0; every frame earlier is +1 for the breaker, every frame later +1 for the thrower.
      const Int breakerAdv = tb.neutral - bf;
      setAdv(def, att, breakerAdv);
      result.push_back(def.name + " breaks " + a.token + " with " + want + " on frame " + std::to_string(bf) + " (" + fmt(breakerAdv) + ")");
      countExchange(att, def, result);
      return;
    }
    case Outcome::Whiff:
      addExh(att, ex.whiff);
      collapseCheck(att);
      resetAdv(att, def);
      if (def.vulnerable && !fromDefender) def.vulnerable.reset();
      result.push_back(who + a.token + " whiffs");
      // Dodged by the target's own evasive move: that move may hit harder for it (Hermes b+2).
      for (Attack& p : pendings_) {
        if (p.attacker != &def || p.target != &att || !p.move->hitStateIfEvaded || !p.move->evasive || !a.startup) continue;
        const Int at = *a.startup + behindOf(a) - behindOf(p);
        if (p.move->evasive->first <= at && at <= p.move->evasive->second) p.evaded = true;
      }
      recordWhiff(att, a.token, loc, result);
      countExchange(att, def, result);
      return;
    case Outcome::Interrupted:
      if (ex.interrupted) addExh(att, *ex.interrupted);
      else warnOnce("interrupted-cost", IssueCode::RULE_UNDEFINED, loc, "The Exhaustion cost of an attack that gets interrupted is undefined (treated as none).");
      result.push_back("interrupts " + att.name + "'s " + a.token);
      return;
    case Outcome::Block:
    case Outcome::PerfectGuard: {
      addExh(att, ex.blocked);
      collapseCheck(att);
      def.blockMark = true; effort(def);
      att.contactMark = def.contactMark = true;
      if (outcome == Outcome::Block) {
        if (!move.guardDamage)
          warnOnce("gd-" + att.kit->id + "-" + a.token, IssueCode::RULE_UNDEFINED, loc, att.kit->character + " " + a.token + " has no guard damage value (treated as 0).");
        if (!(move.kind == "strike" && stanceWith(def, &KitState::blocksFree))) def.guard -= move.guardDamage.value_or(0);
        if (const KitState* k = stanceWith(def, &KitState::reflectGuardOnBlock); k && move.kind == "strike" && move.guardDamage.value_or(0) > 0) {
          att.guard = std::max<Int>(0, att.guard - *move.guardDamage);
          result.push_back(k->name + " returns " + std::to_string(*move.guardDamage) + " guard damage to " + att.name);
        }
        resourceEvent(att, "blocked", loc);
        if (move.onHitGain)
          for (const auto& [rid, g] : *move.onHitGain) {
            const ResourceDef* rd = att.resDefs.find(rid);
            if (!rd || !rd->blockedPercentOfHit) continue;
            att.res[rid] = resOr0(att, rid) + roundHalfUp(g * *rd->blockedPercentOfHit, 100);
            clampRes(att, rid);
          }
        result.push_back(who + a.token + " blocked");
      } else {
        def.guard -= rules_.perfectGuardDamage;
        resourceEvent(att, "perfectGuarded", loc);
        resourceEvent(def, "perfectGuard", loc);
        def.lastPG = true;
        if (def.kit->mimesis && def.kit->mimesis->onPerfectGuard)
          if (auto note = storeMove(def, att, a.token)) result.push_back(def.name + " " + *note);
        result.push_back(fromDefender ? "Perfect Guards " + att.name + "'s " + a.token : a.token + " Perfect Guarded");
      }
      if (blockAdv) setAdv(att, def, *blockAdv);
      countExchange(att, def, result);
      if (def.guard <= 0) {
        def.guard = rules_.guardBreakRefill;
        const StateRule* st = rules_.states.find(rules_.guardBreakState);
        def.vulnerable = Vuln{rules_.guardBreakState, st ? st->window : std::nullopt, st ? st->convertible : false, std::nullopt};
        result.push_back("guard break → " + rules_.guardBreakState + ", guard refills to " + std::to_string(rules_.guardBreakRefill));
      } else if (def.vulnerable) def.vulnerable.reset();
      return;
    }
    case Outcome::Absorbed:
    case Outcome::Hit: {
      const bool hit = outcome == Outcome::Hit;
      att.contactMark = def.contactMark = true;
      if (hit) def.hitMark = true;
      const bool conditioned = distinctConditions(def) > 0;
      // Στέρηση: hitting this fighter costs the attacker, checked at contact before the hit's own effects.
      if (hit && def.kit->whenHit) applyDrain(att, def.kit->whenHit->drain, 1, def.kit->whenHit->name, result);
      bool stackBonus = false;
      std::string pressNote;
      if (move.stackBonus) {
        const Stack* st = def.stacks.find(move.stackBonus->inflict);
        stackBonus = hit && st && st->n - st->dormant >= move.stackBonus->active;
      }
      if (!hit) {
        resourceEvent(def, "absorb", loc);
        if (!rules_.armourDamagePercent)
          warnOnce("armour-damage", IssueCode::RULE_UNDEFINED, loc, "Damage taken through armour is undefined (full damage applied).");
        else if (rules_.armourProvisional)
          warnOnce("armour-damage", IssueCode::PROVISIONAL, loc,
                   "Damage through armour is " + std::to_string(*rules_.armourDamagePercent) + "%" +
                       (rules_.armourDamageRecoverable ? ", all of it recoverable (recovery isn't timed yet)" : "") + ".");
      }
      const std::optional<Vuln>& v = a.wasVulnerable;
      const bool converting = hit && v && v->convertible;
      if (a.step->conversion && !converting) {
        err(IssueCode::REQUIREMENT_UNMET, loc, "Claims a conversion, but " + def.name + " isn't in a convertible state" + (v ? " (" + v->state + " is not convertible)" : "") + ".");
      }
      if (v && v->window && a.startup && *a.startup > *v->window && hit) {
        err(IssueCode::WINDOW_MISS, loc, a.token + " (" + std::to_string(*a.startup) + "f) doesn't fit " + def.name + "'s " + v->state + " window (~" + std::to_string(*v->window) + "f).");
      }
      if (const StateRule* sr = v ? rules_.states.find(v->state) : nullptr; sr && sr->followUpFrames && a.startup && *a.startup > *sr->followUpFrames && converting)
        err(IssueCode::WINDOW_MISS, loc, a.token + " (" + std::to_string(*a.startup) + "f) lands after " + def.name + "'s " + v->state + ": the attacker has about " +
                                             std::to_string(*sr->followUpFrames) + "f left once they've recovered.");
      if (v && v->outOfRange && hit) {
        err(IssueCode::WINDOW_MISS, loc, a.token + " can't reach " + def.name + "'s " + v->state + ": " + *v->outOfRange + ".");
      }
      Int dmg;
      if (!move.damage) {
        warnOnce("dmg-" + att.kit->id + "-" + a.token, IssueCode::RULE_UNDEFINED, loc, att.kit->character + " " + a.token + " has no damage value (treated as 0).");
        dmg = 0;
      } else dmg = *move.damage;
      dmg += harvested * move.seedBonus;
      if (move.witheredBonus && def.wither) dmg += move.witheredBonus;
      // Damage in fixed point: raw / kScale is the damage before rounding.
      Int dmgRaw = dmg * Fixed::kScale;
      if (move.damagePerResource && hit) {
        const auto& r = *move.damagePerResource;
        const Int used = resOr0(att, r.resource);
        dmgRaw += used * r.perUnit.raw;
        att.res[r.resource] = 0;
        result.push_back("spends all " + std::to_string(used) + " " + r.resource);
      }
      const Int lv = layerOf(att);
      Fixed bonus;
      for (const auto& l : att.kit->layers) if (l.level == lv) { bonus = l.damageBonus; break; }
      // total = round(dmg × (1 + bonus) [× multiplier]), computed exactly and rounded half up like
      // Math.round. With four-decimal fixed point the numerator is at most dmg × 10⁴ × 2×10⁴ × 3×10⁴,
      // which stays inside 64 bits for any damage below ~10⁶.
      Int numer = dmgRaw * (Fixed::kScale + bonus.raw);
      Int denom = Fixed::kScale * Fixed::kScale;
      {
        Fixed mult = converting ? rules_.conversionMultiplier : Fixed{Fixed::kScale};
        // Ζυγός at full Burden: its multiplier doesn't stack with a conversion's (the larger one applies).
        if (stackBonus && move.stackBonus->multiplier.raw > mult.raw) mult = move.stackBonus->multiplier;
        if (mult.raw != Fixed::kScale) { numer *= mult.raw; denom *= Fixed::kScale; }
      }
      if (!hit && rules_.armourDamagePercent) { numer *= *rules_.armourDamagePercent; denom *= 100; }
      if (a.enhanced && a.enhanced->damagePercent != 100) { numer *= a.enhanced->damagePercent; denom *= 100; }
      const Int total = rules_.damageRoundsDown ? numer / denom : roundHalfUp(numer, denom);
      const bool wasDown = def.ko;
      const Int healthBefore = def.health;
      if (!def.kit->koByHits) def.health = std::max<Int>(0, def.health - total);
      // A press timed to the hit takes some of the damage back. It can't save anyone from a killing blow.
      if (hit && a.step->hitPress && rules_.presses && move.kind == "strike" && !def.kit->koByHits && def.health > 0) {
        const Int back = total * rules_.presses->hitPressPercent / 100;
        def.health = std::min(healthBefore, def.health + back);
        if (back > 0) pressNote = def.name + " times it: +" + std::to_string(back) + " health";
      }
      // Resources fed by taking damage (Kronus: +1 gauge per 3 health lost), remainder carried over.
      for (const auto& [rid, rd] : def.resDefs) {
        if (!rd.damageTakenPer || healthBefore <= def.health) continue;
        Int& rem = def.damageRemainder[rid];
        rem += healthBefore - def.health;
        def.res[rid] = resOr0(def, rid) + rem / *rd.damageTakenPer;
        rem %= *rd.damageTakenPer;
        clampRes(def, rid);
      }
      if (hit && att.kit->mimesis && att.kit->mimesis->onWhiffPunish && def.last && def.last->outcome == Outcome::Whiff) {
        // A whiff punish stores the whiffed move. The 20f window isn't checked untimed; the whiff is used once.
        if (auto note = storeMove(att, def, def.last->input)) result.push_back(*note);
        def.last->outcome.reset();
      }
      std::vector<std::string> later;  // §6a effects, reported after the hit itself
      if (hit) {
        for (const auto& c : att.conditions.items()) {
          const ConditionRule* cr = condRule(c);
          if (cr && cr->clearsOnCleanHit) { const std::string n = c; att.conditions.erase(n); later.push_back(att.name + " lands clean: " + n + " clears"); break; }
        }
        for (const auto& inf : att.kit->inflicts) {
          if (inf.on != "hit") continue;
          if (!inf.inputs.empty() && std::find(inf.inputs.begin(), inf.inputs.end(), a.token) == inf.inputs.end()) continue;
          placeStacks(att, def, inf, inf.amount, later);
        }
        if (truthy(move.appliesOnHit)) addCondition(def, *move.appliesOnHit, later, att.id);
        // Hitting the placer while any of their stacks is active clears every one of them (Burden).
        for (const auto& inf : def.kit->inflicts) {
          if (!inf.clearsWhenSourceHit) continue;
          bool anyActive = false;
          for (const auto& [id, f] : fighters_) if (const Stack* st = f.stacks.find(inf.key); st && st->by == def.id && st->n - st->dormant > 0) anyActive = true;
          if (!anyActive) continue;
          for (auto& [id, f] : fighters_) if (const Stack* st = f.stacks.find(inf.key); st && st->by == def.id) f.stacks.erase(inf.key);
          later.push_back(def.name + " hit while " + inf.label + " is active: every stack is lost");
        }
        resourceEvent(att, "hit", loc);
        if (converting) resourceEvent(att, "convert:" + v->state, loc);
        if (move.onHitGain) for (const auto& [rid, g] : *move.onHitGain) { att.res[rid] = resOr0(att, rid) + g; clampRes(att, rid); }
        const bool isGrab = move.grab.value_or(move.kind == "throw");
        if (isGrab) {
          resourceEvent(att, "grab", loc);
          for (const auto& inf : att.kit->inflicts) {
            if (inf.on != "grab") continue;
            const Stack* cur = def.stacks.find(inf.key);
            def.stacks[inf.key] = Stack{std::min(inf.max, (cur ? cur->n : 0) + inf.amount), att.id};
            result.push_back(inf.label + " " + std::to_string(def.stacks.find(inf.key)->n));
          }
        }
      }
      const auto& kb = def.kit->koByHits;
      if (kb) {
        result.push_back(a.token + " " + (hit ? "hits" : "absorbed") + " " + def.name + (converting ? " (conversion on " + v->state + ")" : "") +
                         (a.enhanced && a.enhanced->koAsConversion && !converting ? " (enhanced: counts as a conversion)" : ""));
      } else {
        const std::string dmgText = std::to_string(total) + (converting ? " (conversion ×" + formatFixed(rules_.conversionMultiplier) + " on " + v->state + ")" : "");
        result.push_back(a.token + " " + (hit ? "hits" : "absorbed") + " for " + dmgText);
      }
      if (!pressNote.empty()) result.push_back(pressNote);
      result.insert(result.end(), later.begin(), later.end());

      // KO
      bool koNow = false;
      if (kb && hit && !def.ko) {
        if (converting || (a.enhanced && a.enhanced->koAsConversion)) ++def.hitsConversion; else ++def.hitsNormal;
        if (def.hitsConversion >= kb->conversion || def.hitsNormal >= kb->normal) {
          def.ko = true; def.koAt = "#" + stepOrUndefined(loc); koNow = true;
          result.push_back(def.name + " " + kb->label.value_or("KO"));
        }
      }
      if (!kb && def.health <= 0 && !wasDown) {
        def.health = 0;
        def.vulnerable.reset();
        clearBody(def);
        if (def.kit->respawn && def.tier >= def.kit->respawn->minTier) { def.bodiless = true; result.push_back(def.name + " is bodiless"); }
        else { koFighter(def, "#" + stepOrUndefined(loc)); result.push_back(def.name + " down"); }
      }

      // a hit ends the target's airborne sequence (slams, launches and knockdowns all bring them down)
      def.airborne = false; def.airUsed = false; def.rebound = false; def.landingDue.reset();
      if (!koNow) def.vulnerable.reset();
      const std::optional<Env>& env = a.step->env;
      if (hit && att.kit->cycle && move.hasHitEffect("burstBodySeeds")) burstAll(att, true, &def, result);
      if (hit && att.kit->cycle && !def.ko && !def.bodiless) {
        if (move.hasHitEffect("floorSeed")) plant(att, def, false, now_, result);
        if (move.hasHitEffect("bodySeed")) plant(att, def, true, now_ + a.startup.value_or(0), result);
        if (move.hasHitEffect("lastingSeed")) { plant(att, def, true, now_ + a.startup.value_or(0), result); att.seeds.back().lasting = true; }
        if (move.hasHitEffect("pin")) { def.pin = att.seeds.back().serial; result.push_back(def.name + " is Pinned"); }
      }
      // A staggered body can't take a second hit standing (Jacob, 2026-12-28): a strike sends it flying, at
      // normal damage. A grab holds on to it instead, which is what stagger is for.
      const bool ragdoll = hit && v && v->state == "stagger" && move.kind == "strike" && !move.grab.value_or(false);
      std::optional<std::string> state;
      std::optional<RangeGate> splatRange;
      if (!hit) {
        // Absorbed by armour: the damage goes through, the hit state doesn't (Power Crush keeps going).
      } else if (converting) state = env && env->terminal ? *env->terminal : std::string("softKD");  // `??`: an empty string is kept
      else if (a.step->counterHit && truthy(move.counterHitState)) state = move.counterHitState;
      else if (conditioned && truthy(move.hitStateIfConditioned)) state = move.hitStateIfConditioned;
      else if (a.evaded && truthy(move.hitStateIfEvaded)) state = move.hitStateIfEvaded;
      else if (truthy(move.hitState)) state = move.hitState;
      else if (env && truthy(env->terminal)) state = env->terminal;
      if (stackBonus && move.stackBonus->hitState) {
        state = move.stackBonus->hitState;
        result.push_back(std::to_string(move.stackBonus->active) + " active " + move.stackBonus->inflict + " on " + def.name);
      }
      // A hit that already takes them off their feet (launch, crumple, bounce, knockdown) does its own thing.
      if (ragdoll && (!truthy(state) || *state == "stagger")) state = env && truthy(env->terminal) ? *env->terminal : std::string("softKD");
      if (!truthy(state) && !move.onHit && !move.onHitGain) {
        warnOnce("state-" + att.kit->id + "-" + a.token, IssueCode::RULE_UNDEFINED, loc,
                 att.kit->character + " " + a.token + " has no hit state or hit advantage; set env.terminal on the step.");
      }
      if (env && truthy(env->wall)) {
        if (!move.wall && !converting && !ragdoll && !(move.carry && move.carry->raw != 0)) {
          err(IssueCode::REQUIREMENT_UNMET, loc, a.token + " can't wall splat: it isn't a conversion ragdoll, a carry, or a splat move.");
        } else {
          const WallResult w = wallHit(*env->wall, loc);
          if (w == WallResult::Splat) {
            state = "wallSplat";
            const StateRule* ws = rules_.states.find("wallSplat");
            if (!converting && !(move.wall && move.wall->range) && !(ws && ws->carryRange) && move.carry && move.carry->raw != 0) {
              splatRange = carryRangeGate(att, *move.carry, ws ? ws->window : std::nullopt, loc);
              if (splatRange) result.push_back(splatRange->text);
            }
          } else if (w == WallResult::Break) {
            state = "wallBreak";
            result.push_back("wall " + *env->wall + " breaks");
          }
        }
      }
      const bool hasSection = env && truthy(env->section);
      if ((state && *state == "groundBounce") || (hasSection && state != std::optional<std::string>("wallSplat") && state != std::optional<std::string>("wallBreak"))) {
        const CrackResult c = crack(env ? env->section : std::nullopt, loc, a.token + "'s ground bounce");
        if (c == CrackResult::Crater) {
          result.push_back("section " + *env->section + " craters");
          if (!rules_.craterBounceStillBounces) state = "floorBreak";
        } else if (c == CrackResult::Crack) result.push_back("section " + *env->section + " cracks");
      }
      if (truthy(state) && rules_.states.find(*state)) {
        setVulnerableFromState(def, *state);
        if (splatRange && !splatRange->reachable && *state == "wallSplat") def.vulnerable->outOfRange = splatRange->text;
        resetAdv(att, def);
        result.push_back("→ " + *state);
      } else if (truthy(state) && rules_.terminal.find(*state)) {
        const Terminal& t = *rules_.terminal.find(*state);
        setAdv(att, def, t.advantage);
        if (*state != "wallBreak") { def.vulnerable = Vuln{"downed", std::nullopt, false, std::nullopt}; def.downedBy = *state; }
        result.push_back("→ " + *state);
      } else if (move.onHit) {
        setAdv(att, def, *move.onHit - a.recoveryPenalty);
      }
      if (hit && move.endsBehind) result.push_back(att.name + " ends behind " + def.name);
      countExchange(att, def, result);
      if (hit && move.hasHitEffect("rebound")) {
        att.airborne = true;
        att.rebound = true;
        att.landingDue.reset();
        result.push_back("Rebound available");
      }
      // Drains last, so a drain to 0 guard breaks after the hit's own state (Penia's Collector, Famine's Reach).
      if (hit && move.drain) {
        const Int mult = move.drain->doubledUnder && def.conditions.has(*move.drain->doubledUnder) ? 2 : 1;
        applyDrain(def, *move.drain, mult, a.token + (mult == 2 ? " (doubled under " + *move.drain->doubledUnder + ")" : ""), result);
      }
      return;
    }
  }
}

// Fleet Revision. Frames count from the teleport's start: startup (can be hit), gone (can't), arrival.
// Returns the frames it takes. With `resolves: "whiff"` it evades the pending attack aimed at the actor.
Int Validator::teleport(F& actor, const Move& move, Int startup, const std::string& token, const Step& step, const Loc& loc, std::vector<std::string>& result) {
  const Move::Teleport& tp = *move.teleport;
  if (actor.airborne) err(IssueCode::REQUIREMENT_UNMET, loc, token + " is grounded only, and " + actor.name + " is airborne.");
  const Attack* p = nullptr;
  for (const auto& x : pendings_) if (x.target == &actor) { p = &x; break; }
  // Whiff recovery left over from the target's last act also counts as a read.
  F* other = p ? p->attacker : nullptr;
  if (!other) {
    const std::vector<F*> opp = opponentsOf(actor);
    if (truthy(step.target)) other = fighter(*step.target);
    else if (opp.size() == 1) other = opp.front();
  }
  bool read = !p && other && other->last && other->last->outcome == Outcome::Whiff;
  if (p && step.resolves == Outcome::Whiff && p->startup) {
    const Int offset = std::max<Int>(0, p->advAtStart.value_or(0));  // frames before the actor can start
    const Int lands = *p->startup + behindOf(*p);
    const Int late = offset + startup + tp.gone;                     // the last frame gone, starting at once
    const Int delay = step.delay.value_or(std::max<Int>(0, lands - late));
    const Int from = offset + delay + startup;
    // An attack thrown from too far away whiffs on its own, whatever the timing.
    const bool fallsShort = distanceOn() && gap(actor, *p->attacker) > reachOf(*p->attacker, *p->move, p->token);
    if (lands <= from && !fallsShort) {
      err(IssueCode::REQUIREMENT_UNMET, loc, token + " can't evade " + p->token + ": it lands on frame " + std::to_string(lands) + ", during the startup (frames " +
                                                 std::to_string(offset + delay + 1) + "–" + std::to_string(from) + ").");
    }
    const std::optional<Int> rec = p->move->whiffRecovery ? p->move->whiffRecovery : p->move->recovery;
    const Int* def = rules_.clock.recovery.find(p->move->kind);
    const Int ends = lands + rules_.clock.activeFrames + rec.value_or(def ? *def : 0) + p->stageRecovery;
    // A read: he vanished through it, or it had already whiffed and was recovering when he arrived.
    read = (lands > from && lands <= from + tp.gone) || (fallsShort && lands <= from && ends > from + tp.gone);
    teleportAdv_ = ends - (from + tp.gone + (read ? tp.arrivalRead : tp.arrival));
  }
  else if (other) resetAdv(actor, *other);  // nothing to evade: whatever advantage there was is spent
  addExh(actor, tp.exhaustion);
  effort(actor);
  collapseCheck(actor);
  moved(actor, result);
  bool behind = false;
  if (distanceOn() && other) {
    const Int g = gap(actor, *other), least = 2 * rules_.movementBaseline.bodyRadius;
    behind = tp.behindWithin && g <= *tp.behindWithin;
    const Int after = TeleportOption{token, startup, tp}.gapAfter(g, least);
    if (behind && actor.room && other->room) {  // the two swap sides
      const Int length = *actor.room + g + *other->room;
      actor.room = std::max<Int>(0, *other->room - after);
      other->room = std::max<Int>(0, length - after - *actor.room);
      setGap(actor, *other, after);
    } else shift(actor, *other, after);
  } else behind = tp.behindWithin.has_value();
  result.push_back(token + (move.name ? " " + *move.name : std::string()) + (behind && other ? ": behind " + other->name : std::string()) +
                   (read ? " on a read (" + std::to_string(tp.arrivalRead) + "f arrival)" : " (" + std::to_string(tp.arrival) + "f arrival)"));
  const Int frames = startup + tp.gone + (read ? tp.arrivalRead : tp.arrival);
  return opts_.clock ? frames : 0;
}

void Validator::begin() {
  // ---------- fighters ----------
  for (const auto& entry : fight_.fighters) {
    const Kit* kit = kits_.find(entry.id);
    std::vector<std::string> ids;
    if (entry.count && *entry.count != 0) for (Int i = 0; i < *entry.count; ++i) ids.push_back(entry.id + std::to_string(i + 1));
    else ids.push_back(entry.id);
    for (const auto& id : ids) {
      F f;
      f.id = id;
      f.name = entry.count && *entry.count != 0 ? id : entry.name.value_or(kit->character);
      f.group = entry.group.value_or(id);
      f.kit = kit;
      f.move = movementAtTier(*kit, rules_.movementBaseline, entry.tier);
      f.resDefs = kit->resources;
      for (const auto& [rid, def] : entry.resources) f.resDefs.set(rid, def);
      for (const auto& [rid, def] : f.resDefs) {
        const Int* s = entry.start.resources.find(rid);
        f.res.set(rid, s ? *s : def.start.value_or(0));
      }
      f.tier = entry.tier;
      f.tierUp = entry.tierUp;
      f.health = entry.start.health;
      f.guard = entry.start.guard;
      f.exhaustion = entry.start.exhaustion;
      for (const auto& c : entry.start.conditions) f.conditions.add(c);
      f.present = entry.start.present;
      if (kit->cycle && f.tier >= kit->cycle->seasons.front().minTier) f.inStates.add(kit->cycle->seasons.front().id);
      updateStage(f);
      fighters_.set(id, std::move(f));
    }
  }
  // From here on fighters_ never changes size, so F* pointers into it are stable.

  const Loc fightLoc{0, "fight", std::nullopt, std::nullopt, std::nullopt, false};
  std::set<std::string> seenKits;
  for (auto& [fid, f] : fighters_) {
    if (!seenKits.insert(f.kit->id).second) continue;
    if (opts_.clock) continue;  // the clock computes decay and drains
    for (const auto& [rid, def] : f.resDefs) {
      if (def.decay)
        warn(IssueCode::UNTIMED, fightLoc, f.kit->character + "'s " + rid + " decays after " + std::to_string(def.decay->afterFrames) +
                                               "f without contact, but steps carry no frame timing, so decay isn't checked.");
    }
    for (const auto& [sid, st] : f.kit->states) {
      if (st.drainPerSecond)
        warn(IssueCode::UNTIMED, fightLoc,
             f.kit->character + "'s " + st.name + " drains " + std::to_string(st.drainPerSecond->amount) + " " + st.drainPerSecond->resource +
                 "/s, but steps carry no frame timing, so the drain isn't computed. " + st.drainPerSecond->resource + " claims made while it's active are downgraded to warnings.");
    }
  }
  if (opts_.clock) {
    if (!rules_.clock.defined) {
      warn(IssueCode::RULE_UNDEFINED, fightLoc, "The rules have no clock section, so every beat takes 0 frames and nothing time-based happens.");
    } else if (rules_.clock.provisional) {
      std::vector<std::string> rec;
      for (const auto& [k, v] : rules_.clock.recovery) rec.push_back(k + " " + std::to_string(v) + "f");
      warn(IssueCode::PROVISIONAL, fightLoc,
           "Clock on. Steps carry no timing, so beat lengths are provisional defaults: attacks take startup + " + std::to_string(rules_.clock.activeFrames) +
               "f active + recovery (" + join(rec, ", ") + ", or the kit's own), movement tokens take rules.movement frames, dashes and sidesteps use each character's derived length.");
    }
    if (!rules_.guardRegenPerSecond) warn(IssueCode::RULE_UNDEFINED, fightLoc, "Guard regeneration rate is undefined. The clock applies no regen.");
    else if (rules_.guardRegenProvisional)
      warn(IssueCode::PROVISIONAL, fightLoc, "Guard regen is provisional: " + std::to_string(rules_.guardRegenAfterFrames.value_or(0)) + "f without blocking, then +" +
                                              std::to_string(*rules_.guardRegenPerSecond) + "/s, halved when Winded.");
  } else if (rules_.guardRegenPerSecond) {
    warn(IssueCode::UNTIMED, fightLoc,
         "Exhaustion rest (" + std::to_string(rules_.exhaustion.restFrames) + "f idle, then −" + std::to_string(rules_.exhaustion.restDrainPerSecond) +
             "%/s) and guard regen (" + std::to_string(rules_.guardRegenAfterFrames.value_or(0)) + "f without blocking, then +" +
             std::to_string(*rules_.guardRegenPerSecond) + "/s, halved when Winded) aren't checked: steps carry no frame timing.");
  } else {
    warn(IssueCode::UNTIMED, fightLoc,
         "Exhaustion rest (" + std::to_string(rules_.exhaustion.restFrames) + "f idle, then −" + std::to_string(rules_.exhaustion.restDrainPerSecond) +
             "%/s) isn't checked: steps carry no frame timing.");
    warn(IssueCode::RULE_UNDEFINED, fightLoc, "Guard regeneration rate is undefined (Winded halves it). The validator assumes no regen.");
  }
  {
    std::set<std::string> groups;
    for (const auto& [id, f] : fighters_) groups.insert(f.group);
    if (fighters_.size() > 2 && groups.size() > 1 && !rules_.multipleAttackersIndependent)
      warn(IssueCode::RULE_UNDEFINED, fightLoc,
           "All frame data is 1v1. There's no rule for how many attackers can be in startup at once, so overlapping attacks aren't checked against each other.");
  }

  if (fight_.distance)
    for (auto& [ida, fa] : fighters_)
      for (auto& [idb, fb] : fighters_)
        if (fa.group != fb.group) fa.distVs.set(idb, *fight_.distance);
  if (fight_.distance && fight_.arenaLength && fighters_.size() == 2)
    for (auto& [id, f] : fighters_) f.room = std::max<Int>(0, (*fight_.arenaLength - *fight_.distance) / 2);
  for (const auto& [id, f] : fighters_) report_.start.set(id, snapshot(f));

}

void Validator::beginRound(const Round& round) {
  const std::size_t ri = roundsBegun_++;
  rloc_ = Loc{static_cast<Int>(ri + 1), round.name, std::nullopt, std::nullopt, std::nullopt, false};
  const Loc& rloc = rloc_;
  if (fight_.roundMode == "rounds" && ri > 0) {
    for (auto& [id, f] : fighters_) {
      for (const auto& [rid, def] : f.resDefs) if (def.resetsAtRoundStart) f.res[rid] = def.start.value_or(0);
      if (const ConditionRule* cr = condRule("Indicted"); cr && cr->clearsAtRoundEnd && !f.indicted.empty()) { f.indicted = {}; f.conditions.erase("Indicted"); }
    }
  }
  const bool prevHadKO = roundHadKO_;
  roundHadKO_ = false;
  if (round.sets || prevHadKO) {
    for (auto& [id, f] : fighters_) {
      f.airborne = false; f.airUsed = false; f.rebound = false; f.landingDue.reset();
      f.vulnerable.reset(); f.adv.reset(); f.advVs = {}; f.guarding = false; f.lastPG = false;
    }
  }
  if (round.sets) {
    for (const auto& [fid, values] : *round.sets) {
      F* f = fighter(fid);
      if (!f) { err(IssueCode::REQUIREMENT_UNMET, rloc, "Round sets values for \"" + fid + "\", who isn't in this fight."); continue; }
      // Recovery between rounds is skill-based, so the amount is a choreography input; only the cap is checked.
      bool onlyRecovery = rules_.recoveryHealthCap.has_value();
      for (const auto& [k, v] : values) if (k != "health") onlyRecovery = false;
      if (const Int* h = values.find("health"); h && rules_.recoveryHealthCap && !f->ko && *h - f->health > *rules_.recoveryHealthCap) {
        err(IssueCode::REQUIREMENT_UNMET, rloc,
            f->name + " recovers " + std::to_string(*h - f->health) + " health between rounds (" + std::to_string(f->health) + " → " + std::to_string(*h) +
                "); the cap is " + std::to_string(*rules_.recoveryHealthCap) + ".");
      } else if (h && rules_.recoveryHealthCap && f->ko && *h > *rules_.recoveryHealthCap) {
        err(IssueCode::REQUIREMENT_UNMET, rloc,
            f->name + " comes back from a KO with " + std::to_string(*h) + " health; recovery between rounds is capped at " + std::to_string(*rules_.recoveryHealthCap) + ".");
      }
      applySets(*f, values);
      if (onlyRecovery) continue;
      std::vector<std::string> parts;
      for (const auto& [k, v] : values) parts.push_back(k + " " + std::to_string(v));
      warn(IssueCode::RULE_UNDEFINED, rloc,
           f->name + " starts the round with " + join(parts, ", ") + ": set by the choreography" + (truthy(round.setReason) ? " (" + *round.setReason + ")" : "") + ", not computed.");
    }
  }
  rr_ = ReportRound{};
  ReportRound& rr = rr_;
  rr.name = round.name;
  rr.end = round.end;
  rr.startArena = arenaSummary();
  checkClaims(round.claims, rloc, "Round start");
  checkArenaClaims(round.arena, rloc);

}

void Validator::step(const Step& step) {
  const std::size_t ri = roundsBegun_ - 1;
  const Loc& rloc = rloc_;
  ReportRound& rr = rr_;
  if (step.events) for (const auto& e : *step.events) if (e.type == "ko") roundHadKO_ = true;
  F* actorP = truthy(step.actor) ? fighter(*step.actor) : nullptr;
  Loc loc = rloc;
  loc.step = step.n;
  if (actorP) loc.actor = actorP->name;
  else loc.actor = step.actor;
  loc.input = step.input;
  loc.inferred = step.inferred.value_or(false);
  std::vector<std::string> result = std::move(settled_);
  settled_.clear();
  pendingNotes_.clear();
  if (opts_.clock) { tick(carry_, result); carry_ = 0; }
  const Int stepFrame = now_;
  Int stepFrames = 0;

  auto pushRow = [&](const std::string& actorName) {
    LedgerRow row;
    row.round = static_cast<Int>(ri + 1);
    row.step = step.n;
    row.actor = actorName;
    row.input = step.input;
    row.result = join(result, "; ");
    row.note = step.note;
    row.inferred = step.inferred;
    if (opts_.clock) row.frame = stepFrame;
    for (const auto& [id, f] : fighters_) row.fighters.set(id, snapshot(f));
    row.arena = arenaSummary();
    if (!opts_.ledger) rr.rows.clear();  // no-report path: the latest row only (Session::step returns it)
    rr.rows.push_back(std::move(row));
  };

  if (truthy(step.actor) && !actorP) {
    err(IssueCode::REQUIREMENT_UNMET, loc, "Actor \"" + *step.actor + "\" isn't in this fight.");
    return;
  }
  if (!actorP) {
    // narration-only step: `step.events ?? step.arenaEvents`
    if (step.events) applyEvents(*step.events, loc, result);
    else if (step.arenaEvents) applyEvents(*step.arenaEvents, loc, result);
    checkClaims(step.claims, loc, "Step " + stepText(step.n));
    checkArenaClaims(step.arena, loc);
    pushRow("—");
    return;
  }
  F& actor = *actorP;

  if (opts_.checkClaims && step.at) {
    // Per-pair fights check `at` against the step's target (or the only present opponent).
    const F* on = nullptr;
    if (fight_.perPairAdvantage) {
      if (truthy(step.target)) on = fighter(*step.target);
      else {
        std::vector<const F*> opp;
        for (const auto& [id, f] : fighters_) if (f.group != actor.group && f.present) opp.push_back(&f);
        if (opp.size() == 1) on = opp.front();
      }
    }
    const std::optional<Int> have = advOn(actor, on);
    if (have != step.at)
      err(IssueCode::ADVANTAGE_MISMATCH, loc, actor.name + " claimed to act at " + fmt(*step.at) + (on && fight_.perPairAdvantage ? " on " + on->name : "") + ", computed " + (have ? fmt(*have) : "unknown") + ".");
  }
  const std::string koKey = std::to_string(loc.round) + ":" + actor.id;
  if (actor.ko && !koReported_.count(koKey)) {
    koReported_.insert(koKey);
    const auto& kb = actor.kit->koByHits;
    err(IssueCode::REQUIREMENT_UNMET, loc,
        actor.name + " is " + (kb && kb->label ? *kb->label : "down") + " (since " + actor.koAt.value_or("null") + ") and can't act. Reported once per round; the ledger continues as written.");
  }
  if (stageOf(actor).cannotAct && step.input != "—") err(IssueCode::REQUIREMENT_UNMET, loc, actor.name + " is in Collapse (Exhaustion 100) and can't act.");  // "—" is waiting

  actor.guarding = false;
  const bool wasDowned = actor.vulnerable && actor.vulnerable->state == "downed";
  {
    const std::string first = trim(std::string_view(step.input).substr(0, step.input.find(',')));
    const Movement* fm = rules_.movement.find(first);
    if (!(wasDowned && fm && fm->keepsDown)) actor.vulnerable.reset();  // acting means they're out of it (staying down doesn't)
  }
  if (!actor.present) { actor.present = true; result.push_back(actor.name + " enters the fight"); }

  std::vector<Attack> attacks;
  teleportAdv_.reset();
  bool tokenFailed = false;
  std::vector<std::string> tokens;
  {
    std::size_t start = 0;
    const std::string& in = step.input;
    while (true) {
      const std::size_t comma = in.find(',', start);
      std::string t = trim(std::string_view(in).substr(start, comma == std::string::npos ? std::string::npos : comma - start));
      if (!t.empty()) tokens.push_back(std::move(t));
      if (comma == std::string::npos) break;
      start = comma + 1;
    }
  }
  for (const std::string& token : tokens) {
    if (const Movement* mv = rules_.movement.find(token)) {
      if (opts_.clock) stepFrames += movementFrames(*mv, token, actor, loc);
      if (actor.bodiless) err(IssueCode::REQUIREMENT_UNMET, loc, actor.name + " is bodiless: only a respawn is possible.");
      if (mv->landing) {
        if (actor.rebound) {
          err(IssueCode::FRAME_MISMATCH, loc, "Landing recovery after a landed R1→f+2: it now grants Rebound (no landing recovery, approved 2026-12-15). This beat predates that rule.");
        } else if (opts_.checkClaims && step.startup && actor.landingDue && *step.startup != *actor.landingDue) {
          err(IssueCode::FRAME_MISMATCH, loc, "Landing claimed " + std::to_string(*step.startup) + "f; the last air move lands in " + std::to_string(*actor.landingDue) + "f.");
        } else if (!actor.landingDue && !actor.airborne) {
          warn(IssueCode::RULE_UNDEFINED, loc, actor.name + " lands, but no air move with a landing value preceded it.");
        }
        result.push_back("lands" + (actor.landingDue ? " (" + std::to_string(*actor.landingDue) + "f)" : std::string()));
        actor.airborne = false; actor.airUsed = false; actor.landingDue.reset(); actor.rebound = false;
        continue;
      }
      if (mv->dash) { addExh(actor, rules_.exhaustion.dash); effort(actor); collapseCheck(actor); }
      if (token == "quick-rise" && wasDowned && !rules_.groundHitInputs.empty() && actor.downedBy)
        if (const Terminal* t = rules_.terminal.find(*actor.downedBy); t && !t->quickRise)
          err(IssueCode::REQUIREMENT_UNMET, loc, actor.name + " can't quick-rise from a " + *actor.downedBy + ".");
      if (actor.pin && (mv->moves || token == "rise" || token == "quick-rise" || token == "recover"))
        err(IssueCode::REQUIREMENT_UNMET, loc, actor.name + " is Pinned and can't rise until the seed bursts.");
      if (mv->moves) {
        const std::optional<Int> clearAt = clearFrames(*mv, actor, movementFrames(*mv, token, actor, loc));
        stepOnSeed(actor, result, false, clearAt);
        if (clearAt) leaveSeeds(actor);
        if (actor.ko || actor.bodiless) break;  // the seed killed them mid-step: the rest of the input never happens
        moved(actor, result);
        // Movement takes time: advantage shrinks by the frames it takes (it never flips sign).
        const Int frames = movementFrames(*mv, token, actor, loc);
        auto decay = [&](std::optional<Int>& v) {
          if (!v) return;
          const Int mag = std::max<Int>(0, (*v < 0 ? -*v : *v) - frames);
          v = *v < 0 ? -mag : mag;
        };
        decay(actor.adv);
        for (auto& [oid, o] : fighters_) {
          if (o.group == actor.group) continue;
          if (fighters_.size() == 2) decay(o.adv);
          if (Int* x = actor.advVs.find(oid)) { std::optional<Int> v = *x; decay(v); *x = *v; }
          if (Int* y = o.advVs.find(actor.id)) { std::optional<Int> v = *y; decay(v); *y = *v; }
          // 1-D distance: forward closes the gap, back opens it, lateral leaves it.
          if (distanceOn() && (mv->travel == "forward" || mv->travel == "back")) {
            Int mm = 0;
            if (mv->distance) mm = *mv->distance;
            else if (mv->framesFrom == "forwardDash") mm = actor.conditions.has("Spent") ? actor.move.spentForwardDash.distance : actor.move.forwardDash.distance;
            else if (mv->framesFrom == "backDash") mm = actor.move.backDash.distance;
            else {
              const Fixed speed = mv->travel == "forward" ? actor.move.walkForward : actor.move.walkBack;
              mm = speed.raw * frames / Fixed::kScale;
            }
            const Int before = gap(actor, o);
            shift(actor, o, mv->travel == "forward" ? before - mm : before + mm);
          }
        }
      }
      if (mv->guarding) actor.guarding = true;
      if (mv->falls) { actor.vulnerable = Vuln{"downed", std::nullopt, false, std::nullopt}; actor.downedBy = "softKD"; result.push_back("falls, downed"); }
      if (token != "—" && token != "guard" && actor.airborne) { actor.airborne = false; actor.airUsed = false; actor.rebound = false; }
      continue;
    }
    std::vector<const Move*> variants;
    for (const auto& m : actor.kit->moves) if (m.input == token) variants.push_back(&m);
    if (step.expectEmpty) {
      bool any = false;
      for (const Move* m : variants) if (m->tier <= actor.tier) any = true;
      if (any) err(IssueCode::REQUIREMENT_UNMET, loc, "Expected " + token + " to be an empty slot, but " + actor.name + "'s kit has it at this tier.");
      else {
        result.push_back(token + ": empty slot, nothing comes out");
        recordWhiff(actor, token, loc, result);  // an empty slot counts as a whiff, at no Exhaustion cost
      }
      continue;
    }
    if (variants.empty()) {
      err(IssueCode::UNKNOWN_MOVE, loc, actor.name + " has no move \"" + token + "\" in the kit.");
      continue;
    }
    std::vector<const Move*> inTier;
    for (const Move* m : variants) if (m->tier <= actor.tier) inTier.push_back(m);
    if (inTier.empty()) {
      Int need = variants.front()->tier;
      for (const Move* m : variants) need = std::min(need, m->tier);
      err(IssueCode::REQUIREMENT_UNMET, loc, token + " unlocks at Tier " + std::to_string(need) + "; " + actor.name + " is Tier " + std::to_string(actor.tier) + ".");
      continue;
    }
    const Move* movePtr = nullptr;
    std::optional<std::string> firstFail;
    if (actor.kit->mimesis && token == actor.kit->mimesis->input && actor.stored && !actor.bodiless) {
      movePtr = &*actor.stored;
      result.push_back("Μίμησις plays back " + actor.storedFrom);
    }
    for (const Move* m : inTier) {
      if (movePtr) break;
      bool needsBodiless = false;
      std::vector<std::string> fails;
      for (const auto& r : m->requirements) {
        if (r.type == Requirement::Type::Bodiless) needsBodiless = true;
        if (auto f = reqFailure(r, actor)) fails.push_back(*f);
      }
      if (actor.bodiless && !needsBodiless) fails.push_back(actor.name + " is bodiless");
      if (fails.empty()) { movePtr = m; break; }
      if (!firstFail) firstFail = join(fails, "; ");
    }
    if (!movePtr) {
      err(IssueCode::REQUIREMENT_UNMET, loc, token + ": " + firstFail.value_or("undefined") + ".");
      continue;
    }
    const Move& move = *movePtr;
    if (auto by = disabledBy(actor, move, token)) {
      // A disabled input counts as a whiff (Shame: no parry; Numb: one limb pair).
      addExh(actor, rules_.exhaustion.whiff);
      collapseCheck(actor);
      effort(actor);
      result.push_back(token + ": disabled by " + *by + ", nothing comes out (whiff)");
      recordWhiff(actor, token, loc, result);
      if (const ConditionRule* cr = condRule(*by); cr && cr->clearsOnUse) { actor.conditions.erase(*by); actor.numbUntil.reset(); result.push_back(*by + " clears"); }
      continue;
    }
    if (actor.pin) err(IssueCode::REQUIREMENT_UNMET, loc, actor.name + " is Pinned and can't act until the seed bursts.");
    const OrderedSet statesAtStart = actor.inStates;
    // costs: base, state override, state per-use
    OrderedMap<Int> cost = move.cost;
    for (const auto& st : actor.inStates) if (const auto* sc = move.stateCost.find(st)) cost = *sc;
    std::vector<std::string> perUse;
    for (const auto& sid : actor.inStates) {
      const KitState* st = actor.kit->states.find(sid);
      if (st && st->costPerUse && startsWith(token, st->costPerUse->prefix)) {
        const Int* cur = cost.find(st->costPerUse->resource);
        cost.set(st->costPerUse->resource, (cur ? *cur : 0) + st->costPerUse->amount);
        perUse.push_back(sid);
      }
    }
    for (const auto& [rid, amt] : cost) {
      const Int have = resOr0(actor, rid);
      if (have < amt) err(IssueCode::RESOURCE_BELOW_COST, loc, token + " costs " + std::to_string(amt) + " " + rid + "; " + actor.name + " has " + std::to_string(have) + ".");
      else { actor.res[rid] = have - amt; result.push_back("−" + std::to_string(amt) + " " + rid); }
    }
    for (const auto& sid : perUse) {
      const KitState& st = *actor.kit->states.find(sid);
      if (st.exitBelow && resOr0(actor, st.exitBelow->resource) < st.exitBelow->amount) {
        actor.inStates.erase(sid);
        pendingNotes_.push_back(st.name + " ends");
      }
    }
    const StartupInfo su = startupOf(move, actor);
    const bool isAir = std::any_of(move.requirements.begin(), move.requirements.end(), [](const Requirement& r) { return r.type == Requirement::Type::Airborne; });
    const bool enterAir = move.hasEffect("enterAir");
    if (move.hasEffect("jump")) {
      // A plain jump: airborne without spending the one Sky Step per airborne sequence.
      actor.airborne = true; actor.rebound = false; actor.landingDue.reset();
    } else if (enterAir) {
      if (actor.airborne && actor.airUsed) err(IssueCode::REQUIREMENT_UNMET, loc, token + ": one Sky Step per airborne sequence; " + actor.name + " hasn't touched ground.");
      actor.airborne = true; actor.airUsed = true; actor.rebound = false; actor.landingDue = move.landing;
    } else if (!isAir && move.kind != "state" && actor.airborne) {
      actor.airborne = false; actor.airUsed = false; actor.rebound = false; actor.landingDue.reset();  // implied landing
    }
    if (move.hasEffect("resetAirLimit")) { actor.airUsed = false; actor.rebound = false; }
    bool entersState = false;
    for (const auto& e : move.effects) {
      if (startsWith(e, "enterState:")) {
        entersState = true;
        const std::string sid = e.substr(std::string_view("enterState:").size());
        actor.inStates.add(sid);
        actor.stateSince.set(sid, now_);
        result.push_back("enters " + stateName(actor, sid));
      } else if (startsWith(e, "exitState:")) {
        const std::string sid = e.substr(std::string_view("exitState:").size());
        if (actor.inStates.erase(sid)) result.push_back("leaves " + stateName(actor, sid));
      }
    }
    const bool respawns = move.hasEffect("respawn");
    if (respawns && actor.kit->respawn) {
      stepBusy_ = true;
      actor.bodiless = false;
      actor.health = actor.kit->respawn->restoresHealth;
      if (actor.kit->respawn->restoresGuard) actor.guard = *actor.kit->respawn->restoresGuard;
      if (actor.kit->respawn->restoresExhaustion) { actor.exhaustion = *actor.kit->respawn->restoresExhaustion; updateStage(actor); }
      if (!actor.kit->respawn->restoresGuard || !actor.kit->respawn->restoresExhaustion)
        warnOnce("respawn-" + actor.kit->id, IssueCode::RULE_UNDEFINED, loc, "What " + actor.kit->character + "'s respawn restores besides health is undefined.");
      result.push_back(actor.name + " respawns at " + std::to_string(actor.health));
    }
    if (truthy(move.costUndefined))
      warnOnce("cost-" + actor.kit->id + "-" + token, IssueCode::RULE_UNDEFINED, loc, actor.kit->character + " " + token + ": " + *move.costUndefined + " No number is written, so nothing is charged.");
    if (move.advantage) { actor.adv = *move.advantage; }
    if (move.kind == "state" && move.startup.kind == Startup::Kind::None && !respawns && !move.advantage)
      warnOnce("frames-" + actor.kit->id + "-" + token, IssueCode::RULE_UNDEFINED, loc, actor.kit->character + " " + token + " has no frame values defined.");
    const std::string modsText = su.mods.empty() ? std::string() : " (" + std::to_string(*su.base) + " base " + join(su.mods, ", ") + ")";
    if (move.teleport) {
      actor.last = LastAct{token, std::nullopt};
      if (opts_.checkClaims && step.startup && tokens.back() == token && *su.total != *step.startup)
        err(IssueCode::FRAME_MISMATCH, loc, token + ": claimed " + std::to_string(*step.startup) + "f, computed " + std::to_string(*su.total) + "f" + modsText + ".");
      stepFrames += teleport(actor, move, *su.total, token, step, loc, result);
      continue;
    }
    if (enterAir || move.hasEffect("jump") || move.kind == "state" || move.kind == "movement") {
      actor.last = LastAct{token, std::nullopt};
      if (opts_.clock) stepFrames += (su.total ? *su.total : rules_.clock.stateMoveFrames) + move.recovery.value_or(0);
      if (opts_.checkClaims && step.startup && tokens.back() == token && su.total && *su.total != *step.startup) {
        err(IssueCode::FRAME_MISMATCH, loc, token + ": claimed " + std::to_string(*step.startup) + "f, computed " + std::to_string(*su.total) + "f" + modsText + ".");
      }
      if (!entersState && !respawns && !targetedEffects(move)) result.push_back(token == "R1" && enterAir ? "Sky Step" : move.hasEffect("jump") ? "jumps" : token);
      if (targetedEffects(move)) stateEffects(actor, move, token, step, loc, result);
      if (actor.kit->cycle) {
        const bool garden = move.hasEffect("turnSeason") || move.hasEffect("plantSeed");
        if (garden) { effort(actor); stepBusy_ = true; for (F* o : opponentsOf(actor)) resetAdv(actor, *o); }  // planting and turning interrupt rest and regen (provisional)
        if (move.hasEffect("turnSeason")) turnSeason(actor, loc, result);
        if (move.hasEffect("plantSeed")) if (const std::vector<F*> t = targetsOf(actor, step, loc); !t.empty()) plant(actor, *t.front(), false, now_ + su.total.value_or(0), result);
      }
      continue;
    }
    const std::vector<F*> tgts = targetsOf(actor, step, loc);
    if (tgts.empty()) tokenFailed = true;
    const bool isAoE = (step.targets ? step.targets->size() : 0) > 1 || (step.extraTargets && *step.extraTargets != 0);
    bool aoeState = false;
    for (const auto& s : statesAtStart) if (const KitState* st = actor.kit->states.find(s); st && st->aoe) aoeState = true;
    if (isAoE && !aoeState) err(IssueCode::REQUIREMENT_UNMET, loc, token + " hits several targets, but " + actor.name + " isn't in an area-of-effect state.");
    if (opts_.checkClaims && step.startup && su.total && *su.total != *step.startup) {
      err(IssueCode::FRAME_MISMATCH, loc, token + ": claimed " + std::to_string(*step.startup) + "f startup, computed " + std::to_string(*su.total) + "f" + modsText + ".");
    }
    if (isAir) actor.landingDue = move.landing;
    effort(actor);
    for (F* target : tgts) {
      Attack a;
      a.serial = nextSerial_++;
      a.attacker = &actor;
      a.target = target;
      a.move = &move;
      a.token = token;
      a.startup = su.total;
      a.recoveryPenalty = rules_.recoveryPenaltyAffectsAdvantage ? stageOf(actor).recovery.value_or(0) : 0;
      a.stageRecovery = stageOf(actor).recovery.value_or(0);
      a.advAtStart = advOn(actor, target);
      target->present = true;
      if (const Int* n = actor.indicted.find(token)) if (const ConditionRule* cr = condRule("Indicted"); cr && cr->recoveryPerStack) {
        a.stageRecovery += *n * cr->recoveryPerStack;
        if (rules_.recoveryPenaltyAffectsAdvantage) a.recoveryPenalty += *n * cr->recoveryPerStack;
      }
      a.wasVulnerable = target->vulnerable;
      checkPresses(step, a, *target, loc);
      for (const auto& sid : statesAtStart)
        if (const KitState* st = actor.kit->states.find(sid)) if (const auto* en = st->enhances.find(token)) { a.enhanced = *en; break; }
      a.step = &step;
      attacks.push_back(std::move(a));
      stepBusy_ = true;
    }
    if (move.hasEffect("land") && !(step.outcome == Outcome::Hit && move.hasHitEffect("rebound"))) {
      actor.airborne = false; actor.airUsed = false;
    }
  }
  actor.lastPG = false;
  if (step.wait && opts_.clock) stepFrames += *step.wait;

  auto removePending = [&](Int serial) {
    pendings_.erase(std::remove_if(pendings_.begin(), pendings_.end(), [&](const Attack& x) { return x.serial == serial; }), pendings_.end());
  };

  // resolve a pending attack
  if (step.resolves) {
    const Attack* p = nullptr;
    if (step.resolvesFor) { for (const auto& x : pendings_) if (x.attacker->id == *step.resolvesFor) { p = &x; break; } }
    else {
      for (const auto& x : pendings_) if (x.attacker == &actor) { p = &x; break; }
      if (!p) for (const auto& x : pendings_) if (x.target == &actor) { p = &x; break; }
    }
    if (!p) err(IssueCode::UNRESOLVED_ATTACK, loc, std::string("Resolves \"") + outcomeName(*step.resolves) + "\", but there's no pending attack to resolve.");
    else {
      Attack copy = *p;
      removePending(copy.serial);
      if (step.bodyBlock) {
        // Bodies block: the actor steps into the attack's path and takes it instead.
        result.push_back(actor.name + " steps into " + copy.attacker->name + "'s " + copy.token + " (bodies block)");
        copy.target = &actor;
        copy.wasVulnerable = actor.vulnerable;
        copy.advAtStart = advOn(*copy.attacker, &actor);
      }
      applyOutcome(copy, *step.resolves, loc, result, copy.attacker != &actor);
      if (teleportAdv_ && copy.attacker != &actor) setAdv(actor, *copy.attacker, *teleportAdv_);
      if (opts_.clock) stepFrames = std::max(stepFrames, attackFrames(copy, *step.resolves, loc));
    }
  }
  if (step.interrupts) {
    const Attack* p = nullptr;
    for (const auto& x : pendings_) if (x.target == &actor) { p = &x; break; }
    // Multi-fighter: a third party can interrupt an attack aimed at someone else by hitting its attacker.
    if (!p && !attacks.empty()) for (const auto& x : pendings_) if (x.attacker == attacks.front().target) { p = &x; break; }
    if (!p) err(IssueCode::UNRESOLVED_ATTACK, loc, "Interrupts, but there's no pending attack on " + actor.name + " to interrupt.");
    else if (attacks.empty()) err(IssueCode::REQUIREMENT_UNMET, loc, "Interrupts with no attack.");
    else {
      const Attack theirsA = *p;
      Attack& mine = attacks.front();
      if (mine.move->kind == "parry" && theirsA.attacker == mine.target) mine.caughtReach = reachOf(*theirsA.attacker, *theirsA.move, theirsA.token);
      if (mine.move->kind == "parry" && theirsA.step->fromBehind)
        err(IssueCode::REQUIREMENT_UNMET, loc, mine.token + " can't parry " + theirsA.token + ": it comes from behind, outside the front arc.");
      const Int behind = theirsA.advAtStart && *theirsA.advAtStart < 0 ? -*theirsA.advAtStart : 0;
      // A strike beats a throw that lands on the same frame (Phase 3, provisional).
      const bool tieWins = mine.move->kind == "strike" && theirsA.move->kind == "throw";
      if (mine.move->kind == "parry") {
        parryChecks(mine, theirsA, actor, behind, loc);
      } else if (theirsA.startup && mine.startup && !(*mine.startup < *theirsA.startup + behind || (tieWins && *mine.startup == *theirsA.startup + behind))) {
        err(IssueCode::REQUIREMENT_UNMET, loc,
            mine.token + " (" + std::to_string(*mine.startup) + "f) can't interrupt " + theirsA.token + " (" + std::to_string(*theirsA.startup) + "f at " + fmt(-behind) +
                "): it lands on frame " + std::to_string(*theirsA.startup + behind) + ".");
      }
      removePending(theirsA.serial);
      applyOutcome(theirsA, Outcome::Interrupted, loc, result);
      // A parried attack costs what a blocked one does (Jacob, 2026-12-19); one interrupted by a hit costs `interrupted`.
      if (mine.move->kind == "parry") {
        addExh(*theirsA.attacker, rules_.exhaustion.parried.value_or(rules_.exhaustion.blocked));
        collapseCheck(*theirsA.attacker);
        effort(*theirsA.attacker);
      }
    }
  }

  if (!attacks.empty() && step.outcome == Outcome::Clash) {
    // A clash (Dragon Ball FighterZ): two attacks whose active frames overlap cancel each other out.
    const Attack& mine = attacks.front();
    const Attack* p = nullptr;
    for (const auto& x : pendings_) if (x.target == &actor && x.attacker == mine.target) { p = &x; break; }
    if (!p) for (const auto& x : pendings_) if (x.target == &actor) { p = &x; break; }
    if (!p) err(IssueCode::UNRESOLVED_ATTACK, loc, "Clashes, but there's no pending attack on " + actor.name + " to clash with.");
    else {
      const Attack theirs = *p;
      auto lands = [](const Attack& x) { return x.startup.value_or(0) + std::max<Int>(0, -x.advAtStart.value_or(0)); };
      const Int lm = lands(mine), lt = lands(theirs);
      if ((lm > lt ? lm - lt : lt - lm) >= rules_.clock.activeFrames)
        err(IssueCode::REQUIREMENT_UNMET, loc, mine.token + " (lands frame " + std::to_string(lm) + ") and " + theirs.token + " (frame " + std::to_string(lt) +
                                                   ") don't overlap: a clash needs their " + std::to_string(rules_.clock.activeFrames) + " active frames to meet.");
      if (mine.move->kind == "throw" || theirs.move->kind == "throw") err(IssueCode::REQUIREMENT_UNMET, loc, "Throws don't clash.");
      removePending(theirs.serial);
      const Int cost = rules_.clashExhaustion.value_or(rules_.exhaustion.blocked);
      if (!rules_.clashExhaustion) warnOnce("clash-cost", IssueCode::RULE_UNDEFINED, loc, "The Exhaustion cost of a clash is undefined (treated as a block's).");
      for (F* f : {mine.attacker, theirs.attacker}) { addExh(*f, cost); effort(*f); collapseCheck(*f); }
      setAdv(*mine.attacker, *theirs.attacker, 0);
      if (distanceOn()) shift(*mine.attacker, *theirs.attacker, gap(*mine.attacker, *theirs.attacker) + std::max(mine.attacker->move.pushback, theirs.attacker->move.pushback), true);
      result.push_back(mine.token + " clashes with " + theirs.attacker->name + "'s " + theirs.token + ": both cancel");
      if (opts_.clock) stepFrames += std::max(lm, lt) + rules_.clock.activeFrames;  // both cancel on contact and recover at once (provisional)
    }
  } else if (!attacks.empty()) {
    if (step.outcome) {
      Int longest = 0;
      for (const auto& a : attacks) {
        applyOutcome(a, *step.outcome, loc, result);
        if (opts_.clock) longest = std::max(longest, attackFrames(a, *step.outcome, loc));
      }
      stepFrames += longest;
      if (step.extraTargets && *step.extraTargets != 0) result.push_back("and " + std::to_string(*step.extraTargets) + " more");
    } else if (!step.resolves) {
      for (const auto& old : pendings_) {
        if (old.attacker != &actor) continue;
        warn(IssueCode::UNRESOLVED_ATTACK, loc, actor.name + "'s " + old.token + " from step " + stepText(old.step->n) + " never resolved.");
        removePending(old.serial);
        break;
      }
      pendings_.push_back(attacks.front());
      result.push_back(attacks.front().token + " pending (" + (attacks.front().startup ? std::to_string(*attacks.front().startup) : "?") + "f), resolved later");
      actor.last = LastAct{attacks.front().token, std::nullopt};
    }
  } else if (step.outcome && !tokenFailed && !actor.bodiless && !actor.ko && !(!errors_.empty() && errors_.back().step && *errors_.back().step == step.n)) {
    err(IssueCode::REQUIREMENT_UNMET, loc, std::string("Step gives an outcome (") + outcomeName(*step.outcome) + ") but contains no attack.");
  }
  // "—" only settles the actor's own pending attack, so it keeps that attack as the last act (Μίμησις reads it).
  if (step.resolves && attacks.empty() && !(tokens.size() == 1 && tokens.back() == "—")) actor.last = LastAct{tokens.empty() ? std::string() : tokens.back(), std::nullopt};
  if (step.resolves == Outcome::PerfectGuard) actor.lastPG = true;

  {
    std::vector<FightEvent> evs;
    if (step.arenaEvents) evs.insert(evs.end(), step.arenaEvents->begin(), step.arenaEvents->end());
    if (step.events) evs.insert(evs.end(), step.events->begin(), step.events->end());
    applyEvents(evs, loc, result);
  }
  for (auto& [id, f] : fighters_) checkTierUp(f);
  result.insert(result.end(), pendingNotes_.begin(), pendingNotes_.end());

  if (opts_.checkClaims) for (const auto& [fid, v] : step.adv) {
    F* f = fighter(fid);
    if (!f) { err(IssueCode::ADVANTAGE_MISMATCH, loc, "Advantage claim for \"" + fid + "\", who isn't in this fight."); continue; }
    if (f->adv != v) {
      const Attack* a = nullptr;
      for (const auto& x : attacks) if (x.attacker == f) { a = &x; break; }
      const std::string why = a && a->recoveryPenalty ? " — " + stageOf(*f).name + " adds +" + std::to_string(a->recoveryPenalty) + "f recovery, which the claim leaves out" : "";
      err(IssueCode::ADVANTAGE_MISMATCH, loc, f->name + " claimed " + fmt(v) + ", computed " + (f->adv ? fmt(*f->adv) : "unknown") + why + ".");
    }
  }
  if (opts_.checkClaims) for (const auto& [fid, row] : step.advVs) {
    F* f = fighter(fid);
    if (!f) { err(IssueCode::ADVANTAGE_MISMATCH, loc, "Advantage claim for \"" + fid + "\", who isn't in this fight."); continue; }
    for (const auto& [oid, v] : row) {
      F* o = fighter(oid);
      if (!o) { err(IssueCode::ADVANTAGE_MISMATCH, loc, "Advantage claim on \"" + oid + "\", who isn't in this fight."); continue; }
      if (!fight_.perPairAdvantage) { err(IssueCode::ADVANTAGE_MISMATCH, loc, "advVs needs \"advantage\": \"perPair\" on the fight."); break; }
      const std::optional<Int> have = advOn(*f, o);
      if (have != v)
        err(IssueCode::ADVANTAGE_MISMATCH, loc, f->name + " on " + o->name + " claimed " + (v ? fmt(*v) : "none") + ", computed " + (have ? fmt(*have) : "none") + ".");
    }
  }
  for (auto& [id, f] : fighters_) wantCheck(f, result);
  checkClaims(step.claims, loc, "Step " + stepText(step.n));
  checkArenaClaims(step.arena, loc);
  pushRow(actor.name);
  carry_ = stepFrames;
  {
    bool busy = stepBusy_ || !pendings_.empty();
    for (const auto& [id, f] : fighters_) if (f.bodiless || (f.vulnerable && f.vulnerable->state != "downed")) busy = true;
    carryNeutral_ = !busy;
    stepBusy_ = false;
  }
  if (opts_.clock) settleMarks(stepFrames);
}

void Validator::endRound() {
  const Loc& rloc = rloc_;
  for (const auto& p : pendings_) {
    warn(IssueCode::UNRESOLVED_ATTACK, rloc, p.attacker->name + "'s " + p.token + " from step " + stepText(p.step->n) + " never resolved by round end.");
  }
  pendings_.clear();
  report_.rounds.push_back(std::move(rr_));
}

Report Validator::finish() {

  checkClaims(fight_.final, Loc{static_cast<Int>(roundsBegun_), "final", std::nullopt, std::nullopt, std::nullopt, false}, "Final");

  for (const auto& [id, f] : fighters_) report_.final.set(id, snapshot(f));
  report_.fight = fight_.title;
  report_.pass = errors_.empty();
  report_.errors = std::move(errors_);
  report_.warnings = std::move(warnings_);
  report_.arena = std::move(arena_);
  return std::move(report_);
}

Report Validator::run() {
  begin();
  for (const Round& round : fight_.rounds) {
    beginRound(round);
    for (const Step& s : round.steps) step(s);
    endRound();
  }
  return finish();
}

}  // namespace

Report validateFight(const Fight& fight, const Rules& rules, const OrderedMap<Kit>& kits, const RunOptions& opts) {
  return Validator(fight, rules, kits, opts).run();
}

// The Session owns its inputs, so the Validator's references and pending attacks' step pointers stay valid.
struct Session::Impl {
  Fight fight;
  Rules rules;
  OrderedMap<Kit> kits;
  std::deque<Round> rounds;  // deque: stable addresses as it grows
  std::deque<Step> steps;
  Validator v;
  bool inRound = false;
  Impl(Fight f, Rules r, OrderedMap<Kit> k, RunOptions o)
      : fight(std::move(f)), rules(std::move(r)), kits(std::move(k)), v(fight, rules, kits, o) {
    v.begin();
  }
};

Session::Session(Fight fight, Rules rules, OrderedMap<Kit> kits, RunOptions opts) {
  fight.rounds.clear();
  impl_ = std::make_unique<Impl>(std::move(fight), std::move(rules), std::move(kits), opts);
}
Session::~Session() = default;
void Session::beginRound(const std::string& name) {
  Round r;
  r.name = name;
  beginRound(std::move(r));
}
void Session::beginRound(Round r) {
  r.steps.clear();
  impl_->rounds.push_back(std::move(r));
  impl_->v.beginRound(impl_->rounds.back());
  impl_->inRound = true;
}
const LedgerRow& Session::step(Step s) {
  impl_->steps.push_back(std::move(s));
  impl_->v.step(impl_->steps.back());
  return impl_->v.lastRow();
}
void Session::endRound() {
  if (impl_->inRound) impl_->v.endRound();
  impl_->inRound = false;
}
Report Session::finish() {
  endRound();
  return impl_->v.finish();
}
FighterView Session::view(const std::string& id) { return impl_->v.view(id); }
Int Session::backDashFrameToCover(const std::string& id, Int mm) { return impl_->v.backDashFrameToCover(id, mm); }
Int Session::advOn(const std::string& id, const std::string& other) { return impl_->v.advOnPublic(id, other); }
Int Session::gap(const std::string& id, const std::string& other) { return impl_->v.gapPublic(id, other); }
std::vector<MoveOption> Session::options(const std::string& id) { return impl_->v.options(id); }
std::vector<MoveOption> Session::stances(const std::string& id) { return impl_->v.stances(id); }
std::vector<TeleportOption> Session::teleports(const std::string& id) { return impl_->v.teleports(id); }

ParryCatch parryCatches(const std::vector<std::string>& limbs, const std::vector<std::string>& heights, const std::optional<std::string>& limb,
                        const std::optional<std::string>& height) {
  ParryCatch c;
  auto in = [](const std::vector<std::string>& v, const std::string& x) { return std::find(v.begin(), v.end(), x) != v.end(); };
  std::vector<std::string> untagged;
  if (!limbs.empty()) {
    if (!limb) untagged.push_back("limb");
    else if (!in(limbs, *limb)) { c.caught = false; c.why = "it's a " + *limb + " and the parry only catches " + join(limbs, ", "); return c; }
  }
  if (!heights.empty()) {
    if (!height) untagged.push_back("height");
    else if (!in(heights, *height)) { c.caught = false; c.why = "it hits " + *height + " and the parry only catches " + join(heights, ", "); return c; }
  }
  if (!untagged.empty()) c.why = "has no " + join(untagged, " or ") + " tag";
  return c;
}
ParryCatch parryCatches(const Move& parry, const Move& strike) { return parryCatches(parry.catchLimbs, parry.catchHeights, strike.limb, strike.height); }

Int moveReach(const Move& m, const std::string& token, const MovementProfile& body) {
  if (m.reach) return *m.reach;
  if (m.kind == "throw") return body.throwReach;
  const std::size_t last = token.find_last_of("1234");
  return last != std::string::npos && token[last] == '1' ? body.lightReach : body.heavyReach;
}
MovementProfile movementAtTier(const Kit& kit, const MovementBaseline& baseline, Int tier) {
  MovementRatings ratings = kit.movement;
  for (const auto& [minTier, vals] : kit.movementTiers)
    if (tier >= minTier) for (const auto& [lever, v] : vals) ratings.values.set(lever, v);
  return deriveMovement(baseline, ratings);
}
std::vector<std::string> deriveRoles(const MoveOption& o) {
  std::vector<std::string> r;
  if (o.kind == "throw" || o.kind == "parry") { r.push_back(o.kind); return r; }
  if (o.startup <= 12) r.push_back("poke");
  if (o.startup >= 16) r.push_back("heavy");
  if (o.hitState) {
    const std::string& h = *o.hitState;
    if (h == "launch" || h == "groundBounce") r.push_back("launcher");
    else if (h == "hardKD" || h == "softKD") r.push_back("knockdown");
    else if (h == "crumple" || h == "stagger" || h == "latch") r.push_back("setup");
  }
  if (o.onBlock) {
    if (*o.onBlock > 0) r.push_back("plus");
    if (*o.onBlock >= -2) r.push_back("safe");
    if (*o.onBlock <= -10) r.push_back("unsafe");
  }
  if (o.reach >= 1500) r.push_back("long");
  if (o.armour) r.push_back("armour");
  if (o.evasive) r.push_back("evasive");
  return r;
}
Int Session::frame() const { return impl_->v.frame(); }
void Session::settle() { impl_->v.settle(); }
std::size_t Session::errorCount() const { return impl_->v.errorCount(); }
const Rules& Session::rules() const { return impl_->rules; }

}  // namespace ub
