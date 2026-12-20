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
struct Stack { Int n = 0; std::string by; };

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
  std::optional<Int> haltedUntil;  // Collapse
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

 private:
  const Fight& fight_;
  const Rules& rules_;
  const OrderedMap<Kit>& kits_;
  const RunOptions opts_;
  Arena arena_;
  Int now_ = 0;    // clock: the current frame
  Int carry_ = 0;  // clock: frames the previous step took, applied when the next one starts
  bool carryNeutral_ = true;  // clock: the previous step was neutral (no attack, respawn, pending attack or vulnerable fighter)
  bool stepBusy_ = false;
  std::vector<Issue> errors_, warnings_;
  std::set<std::string> warnedOnce_, koReported_;
  OrderedMap<F> fighters_;
  std::vector<Attack> pendings_;
  std::vector<std::string> pendingNotes_;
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
      add += s.n * inf->startupPerStack * doubled;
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
        parts.push_back(std::to_string(v.n) + " " + (i ? i->label : k));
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
    for (const auto& [k, v] : f.stacks) s.stacks.set(k, v.n);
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
        } else if (f.res.contains(k)) actual = num(*f.res.find(k));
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
          if (!st || !st->drainPerSecond) continue;
          const std::string& rid = st->drainPerSecond->resource;
          Int& acc = f.drainAcc[sid];
          acc += st->drainPerSecond->amount;
          while (acc >= 60) { acc -= 60; f.res[rid] = resOr0(f, rid) - 1; clampRes(f, rid); }
          const bool below = st->exitBelow ? resOr0(f, st->exitBelow->resource) < st->exitBelow->amount : resOr0(f, rid) <= 0;
          if (below) ended.push_back(sid);
        }
        for (const auto& sid : ended) { f.inStates.erase(sid); f.drainAcc.erase(sid); notes.push_back(stateName(f, sid) + " ends"); }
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
      f.effortMark = f.blockMark = f.contactMark = false;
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
  void applyOutcome(const Attack& a, Outcome outcome, const Loc& loc, std::vector<std::string>& result, bool fromDefender = false);

  void setVulnerableFromState(F& def, const std::string& state) {
    const StateRule* st = rules_.states.find(state);
    def.vulnerable = Vuln{state, st->window, st->convertible, std::nullopt};
  }
};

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
  if (outcome == Outcome::Hit && move.airTargetOnly && !def.airborne) {
    err(IssueCode::REQUIREMENT_UNMET, loc, a.token + " only connects against an airborne target, and " + def.name + " is grounded.");
  }

  const std::optional<Int> blockAdv = move.onBlock ? std::optional<Int>(*move.onBlock - a.recoveryPenalty) : std::nullopt;

  switch (outcome) {
    case Outcome::Whiff:
      addExh(att, ex.whiff);
      collapseCheck(att);
      att.adv.reset(); def.adv.reset();
      if (def.vulnerable && !fromDefender) def.vulnerable.reset();
      result.push_back(who + a.token + " whiffs");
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
        def.guard -= move.guardDamage.value_or(0);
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
      if (blockAdv) { att.adv = *blockAdv; def.adv = -*blockAdv; }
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
      if (v && v->outOfRange && hit) {
        err(IssueCode::WINDOW_MISS, loc, a.token + " can't reach " + def.name + "'s " + v->state + ": " + *v->outOfRange + ".");
      }
      Int dmg;
      if (!move.damage) {
        warnOnce("dmg-" + att.kit->id + "-" + a.token, IssueCode::RULE_UNDEFINED, loc, att.kit->character + " " + a.token + " has no damage value (treated as 0).");
        dmg = 0;
      } else dmg = *move.damage;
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
      if (converting) { numer *= rules_.conversionMultiplier.raw; denom *= Fixed::kScale; }
      if (!hit && rules_.armourDamagePercent) { numer *= *rules_.armourDamagePercent; denom *= 100; }
      if (a.enhanced && a.enhanced->damagePercent != 100) { numer *= a.enhanced->damagePercent; denom *= 100; }
      const Int total = rules_.damageRoundsDown ? numer / denom : roundHalfUp(numer, denom);
      const bool wasDown = def.ko;
      const Int healthBefore = def.health;
      if (!def.kit->koByHits) def.health = std::max<Int>(0, def.health - total);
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
      if (hit) {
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
        if (def.kit->respawn && def.tier >= def.kit->respawn->minTier) { def.bodiless = true; result.push_back(def.name + " is bodiless"); }
        else { koFighter(def, "#" + stepOrUndefined(loc)); result.push_back(def.name + " down"); }
      }

      // a hit ends the target's airborne sequence (slams, launches and knockdowns all bring them down)
      def.airborne = false; def.airUsed = false; def.rebound = false; def.landingDue.reset();
      if (!koNow) def.vulnerable.reset();
      const std::optional<Env>& env = a.step->env;
      std::optional<std::string> state;
      std::optional<RangeGate> splatRange;
      if (converting) state = env && env->terminal ? *env->terminal : std::string("softKD");  // `??`: an empty string is kept
      else if (a.step->counterHit && truthy(move.counterHitState)) state = move.counterHitState;
      else if (truthy(move.hitState)) state = move.hitState;
      else if (env && truthy(env->terminal)) state = env->terminal;
      if (!truthy(state) && !move.onHit && !move.onHitGain) {
        warnOnce("state-" + att.kit->id + "-" + a.token, IssueCode::RULE_UNDEFINED, loc,
                 att.kit->character + " " + a.token + " has no hit state or hit advantage; set env.terminal on the step.");
      }
      if (env && truthy(env->wall)) {
        if (!move.wall && !converting && !(move.carry && move.carry->raw != 0)) {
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
        att.adv.reset(); def.adv.reset();
        result.push_back("→ " + *state);
      } else if (truthy(state) && rules_.terminal.find(*state)) {
        const Terminal& t = *rules_.terminal.find(*state);
        att.adv = t.advantage; def.adv = -t.advantage;
        if (*state != "wallBreak") def.vulnerable = Vuln{"downed", std::nullopt, false, std::nullopt};
        result.push_back("→ " + *state);
      } else if (move.onHit) {
        const Int adv = *move.onHit - a.recoveryPenalty;
        att.adv = adv; def.adv = -adv;
      }
      if (hit && move.hasHitEffect("rebound")) {
        att.airborne = true;
        att.rebound = true;
        att.landingDue.reset();
        result.push_back("Rebound available");
      }
      return;
    }
  }
}

Report Validator::run() {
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
      MovementRatings ratings = kit->movement;
      for (const auto& [minTier, vals] : kit->movementTiers)
        if (entry.tier >= minTier) for (const auto& [lever, v] : vals) ratings.values.set(lever, v);
      f.move = deriveMovement(rules_.movementBaseline, ratings);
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

  // ---------- run ----------
  Report report;
  for (const auto& [id, f] : fighters_) report.start.set(id, snapshot(f));

  for (std::size_t ri = 0; ri < fight_.rounds.size(); ++ri) {
    const Round& round = fight_.rounds[ri];
    const Loc rloc{static_cast<Int>(ri + 1), round.name, std::nullopt, std::nullopt, std::nullopt, false};
    if (fight_.roundMode == "rounds" && ri > 0) {
      for (auto& [id, f] : fighters_)
        for (const auto& [rid, def] : f.resDefs) if (def.resetsAtRoundStart) f.res[rid] = def.start.value_or(0);
    }
    bool prevHadKO = false;
    if (ri > 0)
      for (const auto& st : fight_.rounds[ri - 1].steps)
        if (st.events) for (const auto& e : *st.events) if (e.type == "ko") prevHadKO = true;
    if (round.sets || prevHadKO) {
      for (auto& [id, f] : fighters_) {
        f.airborne = false; f.airUsed = false; f.rebound = false; f.landingDue.reset();
        f.vulnerable.reset(); f.adv.reset(); f.guarding = false; f.lastPG = false;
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
    ReportRound rr;
    rr.name = round.name;
    rr.end = round.end;
    rr.startArena = arenaSummary();
    checkClaims(round.claims, rloc, "Round start");
    checkArenaClaims(round.arena, rloc);

    for (const Step& step : round.steps) {
      F* actorP = truthy(step.actor) ? fighter(*step.actor) : nullptr;
      Loc loc = rloc;
      loc.step = step.n;
      if (actorP) loc.actor = actorP->name;
      else loc.actor = step.actor;
      loc.input = step.input;
      loc.inferred = step.inferred.value_or(false);
      std::vector<std::string> result;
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
        rr.rows.push_back(std::move(row));
      };

      if (truthy(step.actor) && !actorP) {
        err(IssueCode::REQUIREMENT_UNMET, loc, "Actor \"" + *step.actor + "\" isn't in this fight.");
        continue;
      }
      if (!actorP) {
        // narration-only step: `step.events ?? step.arenaEvents`
        if (step.events) applyEvents(*step.events, loc, result);
        else if (step.arenaEvents) applyEvents(*step.arenaEvents, loc, result);
        checkClaims(step.claims, loc, "Step " + stepText(step.n));
        checkArenaClaims(step.arena, loc);
        pushRow("—");
        continue;
      }
      F& actor = *actorP;

      if (opts_.checkClaims && step.at && actor.adv != step.at) {
        err(IssueCode::ADVANTAGE_MISMATCH, loc, actor.name + " claimed to act at " + fmt(*step.at) + ", computed " + (actor.adv ? fmt(*actor.adv) : "unknown") + ".");
      }
      const std::string koKey = std::to_string(loc.round) + ":" + actor.id;
      if (actor.ko && !koReported_.count(koKey)) {
        koReported_.insert(koKey);
        const auto& kb = actor.kit->koByHits;
        err(IssueCode::REQUIREMENT_UNMET, loc,
            actor.name + " is " + (kb && kb->label ? *kb->label : "down") + " (since " + actor.koAt.value_or("null") + ") and can't act. Reported once per round; the ledger continues as written.");
      }
      if (stageOf(actor).cannotAct) err(IssueCode::REQUIREMENT_UNMET, loc, actor.name + " is in Collapse (Exhaustion 100) and can't act.");

      actor.guarding = false;
      actor.vulnerable.reset();  // acting means they're out of it

      std::vector<Attack> attacks;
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
          if (mv->guarding) actor.guarding = true;
          if (token != "—" && token != "guard" && actor.airborne) { actor.airborne = false; actor.airUsed = false; actor.rebound = false; }
          continue;
        }
        std::vector<const Move*> variants;
        for (const auto& m : actor.kit->moves) if (m.input == token) variants.push_back(&m);
        if (step.expectEmpty) {
          bool any = false;
          for (const Move* m : variants) if (m->tier <= actor.tier) any = true;
          if (any) err(IssueCode::REQUIREMENT_UNMET, loc, "Expected " + token + " to be an empty slot, but " + actor.name + "'s kit has it at this tier.");
          else result.push_back(token + ": empty slot, nothing comes out");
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
        if (enterAir || move.hasEffect("jump") || move.kind == "state" || move.kind == "movement") {
          actor.last = LastAct{token, std::nullopt};
          if (opts_.clock) stepFrames += su.total ? *su.total : rules_.clock.stateMoveFrames;
          if (opts_.checkClaims && step.startup && tokens.back() == token && su.total && *su.total != *step.startup) {
            err(IssueCode::FRAME_MISMATCH, loc, token + ": claimed " + std::to_string(*step.startup) + "f, computed " + std::to_string(*su.total) + "f" + modsText + ".");
          }
          if (!entersState && !respawns) result.push_back(token == "R1" && enterAir ? "Sky Step" : move.hasEffect("jump") ? "jumps" : token);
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
          a.advAtStart = actor.adv;
          a.wasVulnerable = target->vulnerable;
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
          const Attack copy = *p;
          removePending(copy.serial);
          applyOutcome(copy, *step.resolves, loc, result, copy.attacker != &actor);
          if (opts_.clock) stepFrames = std::max(stepFrames, attackFrames(copy, *step.resolves, loc));
        }
      }
      if (step.interrupts) {
        const Attack* p = nullptr;
        for (const auto& x : pendings_) if (x.target == &actor) { p = &x; break; }
        if (!p) err(IssueCode::UNRESOLVED_ATTACK, loc, "Interrupts, but there's no pending attack on " + actor.name + " to interrupt.");
        else if (attacks.empty()) err(IssueCode::REQUIREMENT_UNMET, loc, "Interrupts with no attack.");
        else {
          const Attack theirsA = *p;
          const Attack& mine = attacks.front();
          const Int behind = theirsA.advAtStart && *theirsA.advAtStart < 0 ? -*theirsA.advAtStart : 0;
          if (theirsA.startup && mine.startup && !(*mine.startup < *theirsA.startup + behind)) {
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

      if (!attacks.empty()) {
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
      } else if (step.outcome && !tokenFailed && !(!errors_.empty() && errors_.back().step && *errors_.back().step == step.n)) {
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
    for (const auto& p : pendings_) {
      warn(IssueCode::UNRESOLVED_ATTACK, rloc, p.attacker->name + "'s " + p.token + " from step " + stepText(p.step->n) + " never resolved by round end.");
    }
    pendings_.clear();
    report.rounds.push_back(std::move(rr));
  }

  checkClaims(fight_.final, Loc{static_cast<Int>(fight_.rounds.size()), "final", std::nullopt, std::nullopt, std::nullopt, false}, "Final");

  for (const auto& [id, f] : fighters_) report.final.set(id, snapshot(f));
  report.fight = fight_.title;
  report.pass = errors_.empty();
  report.errors = std::move(errors_);
  report.warnings = std::move(warnings_);
  report.arena = std::move(arena_);
  return report;
}

}  // namespace

Report validateFight(const Fight& fight, const Rules& rules, const OrderedMap<Kit>& kits, const RunOptions& opts) {
  return Validator(fight, rules, kits, opts).run();
}

}  // namespace ub
