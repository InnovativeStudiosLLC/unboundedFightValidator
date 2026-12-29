// JSON → typed structs. Numbers become integers or fixed-point here, at the boundary, so the core
// never sees a float. A fraction where the core needs an integer is rejected as bad input (exit 2),
// rather than silently rounded.

#include <algorithm>
#include <cmath>
#include <fstream>
#include <sstream>
#include <stdexcept>

#include "unbounded/io.hpp"

namespace ub {
namespace {

[[noreturn]] void bad(const std::string& msg) { throw std::runtime_error(msg); }

bool has(const Json& j, const char* k) { return j.is_object() && j.contains(k) && !j.at(k).is_null(); }

Int toInt(const Json& v, const std::string& what) {
  if (v.is_number_integer()) return v.get<Int>();
  if (v.is_number_float()) {
    const double d = v.get<double>();
    if (std::isfinite(d) && std::floor(d) == d && std::fabs(d) < 9e15) return static_cast<Int>(d);
    bad(what + " must be a whole number (got " + v.dump() + ").");
  }
  bad(what + " must be a number (got " + v.dump() + ").");
}

Fixed toFixed(const Json& v, const std::string& what) {
  if (v.is_number_integer()) return Fixed::fromInt(v.get<Int>());
  if (!v.is_number_float()) bad(what + " must be a number (got " + v.dump() + ").");
  const double scaled = v.get<double>() * static_cast<double>(Fixed::kScale);
  const double r = std::round(scaled);
  if (!std::isfinite(scaled) || std::fabs(scaled - r) > 1e-6) bad(what + " has more than 4 decimal places (got " + v.dump() + ").");
  return Fixed{static_cast<Int>(r)};
}

Int reqInt(const Json& j, const char* k, const std::string& ctx) {
  if (!has(j, k)) bad(ctx + ": \"" + k + "\" is required.");
  return toInt(j.at(k), ctx + "." + k);
}
std::optional<Int> optInt(const Json& j, const char* k, const std::string& ctx) {
  if (!has(j, k)) return std::nullopt;
  return toInt(j.at(k), ctx + "." + k);
}
std::optional<Fixed> optFixed(const Json& j, const char* k, const std::string& ctx) {
  if (!has(j, k)) return std::nullopt;
  return toFixed(j.at(k), ctx + "." + k);
}
std::string str(const Json& v, const std::string& what) {
  if (!v.is_string()) bad(what + " must be a string (got " + v.dump() + ").");
  return v.get<std::string>();
}
std::string reqStr(const Json& j, const char* k, const std::string& ctx) {
  if (!has(j, k)) bad(ctx + ": \"" + k + "\" is required.");
  return str(j.at(k), ctx + "." + k);
}
std::optional<std::string> optStr(const Json& j, const char* k, const std::string& ctx) {
  if (!has(j, k)) return std::nullopt;
  return str(j.at(k), ctx + "." + k);
}
// JS truthiness for flags: a missing, null or false value is false.
bool flag(const Json& j, const char* k) {
  if (!has(j, k)) return false;
  const Json& v = j.at(k);
  if (v.is_boolean()) return v.get<bool>();
  if (v.is_number()) return v.get<double>() != 0;
  if (v.is_string()) return !v.get<std::string>().empty();
  return true;
}
std::optional<bool> optBool(const Json& j, const char* k) {
  if (!has(j, k)) return std::nullopt;
  return flag(j, k);
}
std::vector<std::string> strList(const Json& j, const char* k, const std::string& ctx) {
  std::vector<std::string> out;
  if (!has(j, k)) return out;
  if (!j.at(k).is_array()) bad(ctx + "." + k + " must be an array.");
  for (const auto& x : j.at(k)) out.push_back(str(x, ctx + "." + k + "[]"));
  return out;
}
OrderedMap<Int> intMap(const Json& j, const char* k, const std::string& ctx) {
  OrderedMap<Int> out;
  if (!has(j, k)) return out;
  if (!j.at(k).is_object()) bad(ctx + "." + k + " must be an object.");
  for (const auto& [key, v] : j.at(k).items()) out.set(key, toInt(v, ctx + "." + k + "." + key));
  return out;
}
const Json& obj(const Json& j, const std::string& what) {
  if (!j.is_object()) bad(what + " must be an object.");
  return j;
}

// How JS String() prints a JSON value (used only for claim messages about arrays and objects).
std::string jsString(const Json& v) {
  if (v.is_string()) return v.get<std::string>();
  if (v.is_null()) return "null";
  if (v.is_boolean()) return v.get<bool>() ? "true" : "false";
  if (v.is_array()) {
    std::string out;
    bool first = true;
    for (const auto& x : v) { if (!first) out += ","; first = false; if (!x.is_null()) out += jsString(x); }
    return out;
  }
  if (v.is_object()) return "[object Object]";
  return v.dump();
}

Value toValue(const Json& v, const std::string& what) {
  Value out;
  if (v.is_number()) { out.kind = Value::Kind::Number; out.number = toInt(v, what); }
  else if (v.is_string()) { out.kind = Value::Kind::String; out.text = v.get<std::string>(); }
  else if (v.is_boolean()) { out.kind = Value::Kind::Bool; out.flag = v.get<bool>(); }
  else if (v.is_null()) out.kind = Value::Kind::Null;
  else { out.kind = Value::Kind::Other; out.text = jsString(v); }
  return out;
}

Outcome toOutcome(const Json& v, const std::string& what) {
  const std::string s = str(v, what);
  if (s == "hit") return Outcome::Hit;
  if (s == "block") return Outcome::Block;
  if (s == "perfect-guard") return Outcome::PerfectGuard;
  if (s == "whiff") return Outcome::Whiff;
  if (s == "absorbed") return Outcome::Absorbed;
  if (s == "interrupted") return Outcome::Interrupted;
  if (s == "clash") return Outcome::Clash;
  if (s == "broken") return Outcome::Broken;
  bad(what + ": unknown outcome \"" + s + "\".");
}

KeyOrder keyOrder(const Json& j, std::initializer_list<const char*> known) {
  KeyOrder o;
  for (const auto& [k, v] : j.items()) {
    o.keys.push_back(k);
    bool isKnown = false;
    for (const char* kk : known) if (k == kk) isKnown = true;
    if (!isKnown) o.unknown.emplace_back(k, v.dump());
  }
  return o;
}

// ---------- kits ----------

Startup parseStartup(const Json& j, const char* k, const std::string& ctx) {
  Startup s;
  if (!has(j, k)) return s;
  const Json& v = j.at(k);
  if (v.is_number()) { s.kind = Startup::Kind::Number; s.value = toInt(v, ctx + "." + k); }
  else if (v.is_object()) { s.kind = Startup::Kind::Split; s.ground = optInt(v, "ground", ctx + "." + k); s.air = optInt(v, "air", ctx + "." + k); }
  else bad(ctx + "." + k + " must be a number, an object or null.");
  return s;
}

Requirement parseRequirement(const Json& j, const std::string& ctx) {
  obj(j, ctx);
  Requirement r;
  const std::string t = reqStr(j, "type", ctx);
  using T = Requirement::Type;
  if (t == "airborne") r.type = T::Airborne;
  else if (t == "bodiless") r.type = T::Bodiless;
  else if (t == "afterHit") { r.type = T::AfterHit; r.input = reqStr(j, "input", ctx); }
  else if (t == "afterPerfectGuard") r.type = T::AfterPerfectGuard;
  else if (t == "minResource") { r.type = T::MinResource; r.resource = reqStr(j, "resource", ctx); r.amount = reqInt(j, "amount", ctx); }
  else if (t == "inState") { r.type = T::InState; r.state = reqStr(j, "state", ctx); }
  else bad(ctx + ": unknown requirement type \"" + t + "\".");
  return r;
}

Move::Drain parseDrain(const Json& j, const std::string& ctx) {
  obj(j, ctx);
  Move::Drain d;
  d.resource = optInt(j, "resource", ctx).value_or(0);
  d.guardPercent = optInt(j, "guardPercent", ctx).value_or(0);
  d.doubledUnder = optStr(j, "doubledUnder", ctx);
  return d;
}

Move parseMove(const Json& j, const std::string& ctx0) {
  obj(j, ctx0);
  Move m;
  m.input = reqStr(j, "input", ctx0);
  const std::string ctx = ctx0 + " " + m.input;
  m.name = optStr(j, "name", ctx);
  m.tier = reqInt(j, "tier", ctx);
  m.kind = reqStr(j, "kind", ctx);
  m.startup = parseStartup(j, "startup", ctx);
  m.onBlock = optInt(j, "onBlock", ctx);
  m.onHit = optInt(j, "onHit", ctx);
  m.hitState = optStr(j, "hitState", ctx);
  m.counterHitState = optStr(j, "counterHitState", ctx);
  m.damage = optInt(j, "damage", ctx);
  m.guardDamage = optInt(j, "guardDamage", ctx);
  m.carry = optFixed(j, "carry", ctx);
  if (has(j, "wall")) { WallSpec w; w.range = optFixed(j.at("wall"), "range", ctx + ".wall"); m.wall = w; }
  m.landing = optInt(j, "landing", ctx);
  m.recovery = optInt(j, "recovery", ctx);
  m.whiffRecovery = optInt(j, "whiffRecovery", ctx);
  m.advantage = optInt(j, "advantage", ctx);
  if (has(j, "requires")) for (const auto& r : j.at("requires")) m.requirements.push_back(parseRequirement(r, ctx + ".requires[]"));
  m.cost = intMap(j, "cost", ctx);
  m.effects = strList(j, "effects", ctx);
  m.hitEffects = strList(j, "hitEffects", ctx);
  m.grab = has(j, "grab") ? std::optional<bool>(flag(j, "grab")) : std::nullopt;
  m.airTargetOnly = flag(j, "airTargetOnly");
  if (has(j, "onHitGain")) m.onHitGain = intMap(j, "onHitGain", ctx);
  if (has(j, "stateCost")) for (const auto& [sid, v] : j.at("stateCost").items()) {
    OrderedMap<Int> c;
    for (const auto& [rid, amt] : v.items()) c.set(rid, toInt(amt, ctx + ".stateCost." + sid + "." + rid));
    m.stateCost.set(sid, std::move(c));
  }
  m.costUndefined = optStr(j, "costUndefined", ctx);
  if (has(j, "damagePerResource")) {
    const Json& d = j.at("damagePerResource");
    const auto per = optFixed(d, "perUnit", ctx + ".damagePerResource");
    if (!per) bad(ctx + ".damagePerResource.perUnit is required.");
    m.damagePerResource = DamagePerResource{reqStr(d, "resource", ctx + ".damagePerResource"), *per};
  }
  m.hitStateIfConditioned = optStr(j, "hitStateIfConditioned", ctx);
  m.hitStateIfEvaded = optStr(j, "hitStateIfEvaded", ctx);
  m.endsBehind = flag(j, "endsBehind");
  if (has(j, "teleport")) {
    const Json& t = j.at("teleport");
    const std::string tctx = ctx + ".teleport";
    if (m.kind != "movement") bad(tctx + ": only a movement move can teleport.");
    if (m.startup.kind != Startup::Kind::Number) bad(tctx + ": needs a startup.");
    Move::Teleport tp;
    tp.gone = reqInt(t, "gone", tctx);
    tp.arrival = reqInt(t, "arrival", tctx);
    tp.arrivalRead = optInt(t, "arrivalRead", tctx).value_or(tp.arrival);
    tp.distance = reqInt(t, "distance", tctx);
    tp.exhaustion = optInt(t, "exhaustion", tctx).value_or(0);
    tp.behindWithin = optInt(t, "behindWithin", tctx);
    if (tp.gone < 1 || tp.arrival < 0 || tp.arrivalRead < 0 || tp.distance < 0) bad(tctx + ": gone must be at least 1, the rest 0 or more.");
    m.teleport = tp;
  }
  if (has(j, "onContact")) {
    const Json& c = j.at("onContact");
    m.onContact = Move::OnContact{optInt(c, "forward", ctx + ".onContact").value_or(0), optInt(c, "exhaustion", ctx + ".onContact").value_or(0)};
  }
  if (m.hitStateIfEvaded && !has(j, "evasive")) bad(ctx + ".hitStateIfEvaded needs evasive frames.");
  if (has(j, "drain")) m.drain = parseDrain(j.at("drain"), ctx + ".drain");
  if (has(j, "stackBonus")) {
    const Json& b = j.at("stackBonus");
    const std::string bctx = ctx + ".stackBonus";
    Move::StackBonus sb;
    sb.inflict = reqStr(b, "inflict", bctx);
    sb.active = reqInt(b, "active", bctx);
    sb.hitState = optStr(b, "hitState", bctx);
    sb.multiplier = optFixed(b, "multiplier", bctx).value_or(Fixed{Fixed::kScale});
    m.stackBonus = sb;
  }
  m.appliesOnHit = optStr(j, "appliesOnHit", ctx);
  m.reach = optInt(j, "reach", ctx);
  m.hitsGrounded = flag(j, "hitsGrounded");
  m.unbreakable = flag(j, "unbreakable");
  m.roles = strList(j, "roles", ctx);
  if (has(j, "tracks")) m.tracks = flag(j, "tracks");
  m.limb = optStr(j, "limb", ctx);
  m.height = optStr(j, "height", ctx);
  if (m.height && *m.height != "high" && *m.height != "mid" && *m.height != "low") bad(ctx + ".height: high, mid or low, got \"" + *m.height + "\".");
  m.catchWindow = optInt(j, "catchWindow", ctx);
  m.catchRange = optInt(j, "catchRange", ctx);
  if (has(j, "catches")) {
    const Json& c = j.at("catches");
    m.catchLimbs = strList(c, "limb", ctx + ".catches");
    m.catchHeights = strList(c, "height", ctx + ".catches");
    for (const auto& h : m.catchHeights)
      if (h != "high" && h != "mid" && h != "low") bad(ctx + ".catches.height: high, mid or low, got \"" + h + "\".");
  }
  if ((m.catchWindow || m.catchRange || has(j, "catches")) && m.kind != "parry") bad(ctx + ": catchWindow, catchRange and catches are for parries.");
  if (m.catchWindow && *m.catchWindow < 1) bad(ctx + ".catchWindow: at least 1 frame.");
  for (const char* key : {"armour", "evasive"}) {
    if (!has(j, key)) continue;
    const Json& w = j.at(key);
    if (!w.is_array() || w.size() != 2) throw std::runtime_error(ctx + "." + key + " must be [firstFrame, lastFrame].");
    const std::pair<Int, Int> f{toInt(w[0], ctx + "." + key), toInt(w[1], ctx + "." + key)};
    if (f.first < 1 || f.second < f.first) throw std::runtime_error(ctx + "." + key + " must be [firstFrame, lastFrame] with 1 ≤ first ≤ last.");
    (std::string(key) == "armour" ? m.armour : m.evasive) = f;
  }
  m.breakInput = optStr(j, "breakInput", ctx);
  m.downedOnly = flag(j, "downedOnly");
  m.behindOnly = flag(j, "behindOnly");
  m.seedBonus = optInt(j, "seedBonus", ctx).value_or(0);
  m.witheredBonus = optInt(j, "witheredBonus", ctx).value_or(0);
  return m;
}

ResourceDef parseResourceDef(const Json& j, const std::string& ctx) {
  obj(j, ctx);
  ResourceDef d;
  d.minTier = optInt(j, "minTier", ctx);
  d.min = optInt(j, "min", ctx);
  d.max = optInt(j, "max", ctx);
  d.start = optInt(j, "start", ctx);
  d.events = intMap(j, "events", ctx);
  if (has(j, "eventsInState")) for (const auto& [sid, v] : j.at("eventsInState").items()) {
    OrderedMap<Int> e;
    for (const auto& [ev, amt] : v.items()) e.set(ev, toInt(amt, ctx + ".eventsInState." + sid + "." + ev));
    d.eventsInState.set(sid, std::move(e));
  }
  d.undefinedEvents = strList(j, "undefinedEvents", ctx);
  if (has(j, "decay")) {
    const Json& x = j.at("decay");
    d.decay = Decay{reqInt(x, "afterFrames", ctx + ".decay"), reqInt(x, "everyFrames", ctx + ".decay"), reqInt(x, "amount", ctx + ".decay")};
  }
  d.resetsAtRoundStart = flag(j, "resetsAtRoundStart");
  d.blockedPercentOfHit = optInt(j, "blockedPercentOfHit", ctx);
  d.damageTakenPer = optInt(j, "damageTakenPer", ctx);
  if (d.damageTakenPer && *d.damageTakenPer <= 0) bad(ctx + ".damageTakenPer must be positive.");
  return d;
}

OrderedMap<ResourceDef> parseResources(const Json& j, const char* k, const std::string& ctx) {
  OrderedMap<ResourceDef> out;
  if (!has(j, k)) return out;
  for (const auto& [rid, v] : j.at(k).items()) out.set(rid, parseResourceDef(v, ctx + "." + k + "." + rid));
  return out;
}

// ---------- arena ----------

Arena parseArena(const Json& j) {
  obj(j, "arena");
  Arena a;
  a.order = keyOrder(j, {"name", "strata", "sections", "walls"});
  a.name = optStr(j, "name", "arena");
  if (!has(j, "strata") || !j.at("strata").is_array()) bad("arena.strata must be an array.");
  for (const auto& s : j.at("strata")) {
    obj(s, "arena.strata[]");
    Stratum st;
    st.layer = reqInt(s, "layer", "arena.strata[]");
    st.crackLimit = reqInt(s, "crackLimit", "arena.strata[]");
    st.order = keyOrder(s, {"layer", "crackLimit"});
    a.strata.push_back(std::move(st));
  }
  if (!has(j, "sections")) bad("arena.sections is required.");
  for (const auto& [id, s] : j.at("sections").items()) {
    const std::string ctx = "arena.sections." + id;
    obj(s, ctx);
    Section sec;
    sec.layer = reqInt(s, "layer", ctx);
    sec.cracks = reqInt(s, "cracks", ctx);
    sec.state = optStr(s, "state", ctx);
    if (has(s, "lip")) {
      const Json& l = s.at("lip");
      if (l.is_array()) { sec.lip.kind = Lip::Kind::List; for (const auto& w : l) sec.lip.list.push_back(str(w, ctx + ".lip[]")); }
      else if (l.is_object()) {
        sec.lip.kind = Lip::Kind::ByLayer;
        for (const auto& [layer, ws] : l.items()) {
          std::vector<std::string> v;
          for (const auto& w : ws) v.push_back(str(w, ctx + ".lip." + layer + "[]"));
          sec.lip.byLayer.set(layer, std::move(v));
        }
      } else bad(ctx + ".lip must be a list or an object.");
    }
    sec.order = keyOrder(s, {"layer", "cracks", "state", "lip"});
    a.sections.set(id, std::move(sec));
  }
  a.hasWalls = has(j, "walls");
  if (a.hasWalls) for (const auto& [id, w] : j.at("walls").items()) {
    obj(w, "arena.walls." + id);
    Wall wall;
    wall.state = optStr(w, "state", "arena.walls." + id).value_or("intact");
    wall.order = keyOrder(w, {"state"});
    a.walls.set(id, std::move(wall));
  }
  return a;
}

// ---------- fights ----------

Claims parseClaims(const Json& j, const std::string& ctx) {
  Claims out;
  for (const auto& [fid, c] : obj(j, ctx).items()) {
    FighterClaim fc;
    for (const auto& [k, v] : obj(c, ctx + "." + fid).items()) fc.set(k, toValue(v, ctx + "." + fid + "." + k));
    out.set(fid, std::move(fc));
  }
  return out;
}
ArenaClaims parseArenaClaims(const Json& j, const std::string& ctx) {
  ArenaClaims out;
  for (const auto& [id, c] : obj(j, ctx).items()) {
    OrderedMap<Value> m;
    for (const auto& [k, v] : obj(c, ctx + "." + id).items()) m.set(k, toValue(v, ctx + "." + id + "." + k));
    out.set(id, std::move(m));
  }
  return out;
}

FightEvent parseEvent(const Json& j, const std::string& ctx) {
  obj(j, ctx);
  FightEvent e;
  e.type = reqStr(j, "type", ctx);
  e.fighters = strList(j, "fighters", ctx);
  e.extra = optInt(j, "extra", ctx);
  e.reason = optStr(j, "reason", ctx).value_or("undefined");
  e.fighter = optStr(j, "fighter", ctx).value_or("undefined");
  e.values = intMap(j, "values", ctx);
  e.state = optStr(j, "state", ctx).value_or("");
  e.wallState = optStr(j, "state", ctx);
  e.tier = optInt(j, "tier", ctx).value_or(0);
  e.section = optStr(j, "section", ctx);
  e.wall = optStr(j, "wall", ctx);
  e.amount = optInt(j, "amount", ctx);
  return e;
}
std::vector<FightEvent> parseEvents(const Json& j, const std::string& ctx) {
  if (!j.is_array()) bad(ctx + " must be an array.");
  std::vector<FightEvent> out;
  for (const auto& e : j) out.push_back(parseEvent(e, ctx + "[]"));
  return out;
}

Step parseStep(const Json& j, const std::string& ctx0) {
  obj(j, ctx0);
  Step s;
  if (!has(j, "n")) bad(ctx0 + ": every step needs an \"n\".");
  if (j.at("n").is_string()) s.n = j.at("n").get<std::string>();
  else s.n = toInt(j.at("n"), ctx0 + ".n");
  const std::string ctx = ctx0 + " #" + stepText(s.n);
  s.actor = optStr(j, "actor", ctx);
  s.target = optStr(j, "target", ctx);
  if (has(j, "targets")) s.targets = strList(j, "targets", ctx);
  s.extraTargets = optInt(j, "extraTargets", ctx);
  s.expectEmpty = optStr(j, "expect", ctx) == std::optional<std::string>("empty");
  s.resolvesFor = optStr(j, "resolvesFor", ctx);
  s.input = reqStr(j, "input", ctx);
  s.startup = optInt(j, "startup", ctx);
  s.at = optInt(j, "at", ctx);
  if (has(j, "outcome")) s.outcome = toOutcome(j.at("outcome"), ctx + ".outcome");
  if (has(j, "resolves")) s.resolves = toOutcome(j.at("resolves"), ctx + ".resolves");
  s.interrupts = flag(j, "interrupts");
  s.conversion = flag(j, "conversion");
  s.counterHit = flag(j, "counterHit");
  s.mash = optInt(j, "mash", "step").value_or(0);
  s.overpress = flag(j, "overpress");
  s.timedBlock = flag(j, "timedBlock");
  s.hitPress = flag(j, "hitPress");
  if (has(j, "env")) {
    obj(j.at("env"), ctx + ".env");
    const Json& e = j.at("env");
    s.env = Env{optStr(e, "section", ctx + ".env"), optStr(e, "wall", ctx + ".env"), optStr(e, "terminal", ctx + ".env")};
  }
  s.adv = intMap(j, "adv", ctx);
  if (has(j, "claims")) s.claims = parseClaims(j.at("claims"), ctx + ".claims");
  if (has(j, "arena")) s.arena = parseArenaClaims(j.at("arena"), ctx + ".arena");
  if (has(j, "arenaEvents")) s.arenaEvents = parseEvents(j.at("arenaEvents"), ctx + ".arenaEvents");
  if (has(j, "events")) s.events = parseEvents(j.at("events"), ctx + ".events");
  s.inferred = optBool(j, "inferred");
  s.note = optStr(j, "note", ctx);
  s.fromBehind = flag(j, "fromBehind");
  s.bodyBlock = flag(j, "bodyBlock");
  s.breakFrame = optInt(j, "breakFrame", ctx);
  s.wait = optInt(j, "wait", ctx);
  s.delay = optInt(j, "delay", ctx);
  if (s.delay && *s.delay < 0) bad(ctx + ".delay: 0 or more.");
  s.breakInput = optStr(j, "breakInput", ctx);
  if (has(j, "advVs")) for (const auto& [fid, m] : obj(j.at("advVs"), ctx + ".advVs").items()) {
    OrderedMap<std::optional<Int>> row;
    for (const auto& [oid, v] : obj(m, ctx + ".advVs." + fid).items())
      row.set(oid, v.is_null() ? std::nullopt : std::optional<Int>(toInt(v, ctx + ".advVs." + fid + "." + oid)));
    s.advVs.set(fid, std::move(row));
  }
  return s;
}

Round parseRound(const Json& j, const std::string& ctx0) {
  obj(j, ctx0);
  Round r;
  r.name = reqStr(j, "name", ctx0);
  const std::string ctx = "round \"" + r.name + "\"";
  if (has(j, "sets")) {
    OrderedMap<OrderedMap<Int>> sets;
    for (const auto& [fid, v] : obj(j.at("sets"), ctx + ".sets").items()) {
      OrderedMap<Int> m;
      for (const auto& [k, x] : obj(v, ctx + ".sets." + fid).items()) m.set(k, toInt(x, ctx + ".sets." + fid + "." + k));
      sets.set(fid, std::move(m));
    }
    r.sets = std::move(sets);
  }
  r.setReason = optStr(j, "setReason", ctx);
  if (has(j, "claims")) r.claims = parseClaims(j.at("claims"), ctx + ".claims");
  if (has(j, "arena")) r.arena = parseArenaClaims(j.at("arena"), ctx + ".arena");
  if (!has(j, "steps") || !j.at("steps").is_array()) bad(ctx + ".steps must be an array.");
  for (const auto& s : j.at("steps")) r.steps.push_back(parseStep(s, ctx + " step"));
  r.end = optStr(j, "end", ctx);
  return r;
}

FighterEntry parseEntry(const Json& j) {
  obj(j, "fighters[]");
  FighterEntry e;
  e.id = reqStr(j, "id", "fighters[]");
  const std::string ctx = "fighter " + e.id;
  e.name = optStr(j, "name", ctx);
  e.tier = reqInt(j, "tier", ctx);
  e.count = optInt(j, "count", ctx);
  e.group = optStr(j, "group", ctx);
  e.resources = parseResources(j, "resources", ctx);
  if (has(j, "tierUp")) {
    const Json& t = j.at("tierUp");
    e.tierUp = TierUp{reqStr(t, "resource", ctx + ".tierUp"), reqInt(t, "at", ctx + ".tierUp"), reqInt(t, "tier", ctx + ".tierUp")};
  }
  if (!has(j, "start")) bad(ctx + ": \"start\" is required.");
  obj(j.at("start"), ctx + ".start");
  const Json& s = j.at("start");
  e.start.health = reqInt(s, "health", ctx + ".start");
  e.start.guard = reqInt(s, "guard", ctx + ".start");
  e.start.exhaustion = reqInt(s, "exhaustion", ctx + ".start");
  e.start.resources = intMap(s, "resources", ctx + ".start");
  e.start.conditions = strList(s, "conditions", ctx + ".start");
  if (has(s, "present")) e.start.present = flag(s, "present");
  return e;
}

Fight parseFight(const Json& j) {
  obj(j, "fight");
  Fight f;
  f.id = optStr(j, "id", "fight").value_or("undefined");
  f.title = reqStr(j, "title", "fight");
  f.status = optStr(j, "status", "fight").value_or("");
  f.no = optInt(j, "no", "fight");
  if (has(j, "source")) {
    f.sourceUrl = optStr(j.at("source"), "url", "fight.source");
    f.sourceOutcome = optStr(j.at("source"), "outcome", "fight.source");
  }
  f.draftNote = optStr(j, "draftNote", "fight");
  f.roundMode = optStr(j, "roundMode", "fight").value_or("phases");
  f.distance = optInt(j, "distance", "fight");
  f.arenaLength = optInt(j, "arenaLength", "fight");
  if (auto adv = optStr(j, "advantage", "fight")) {
    if (*adv != "perPair" && *adv != "single") bad("fight.advantage must be \"perPair\" or \"single\".");
    f.perPairAdvantage = *adv == "perPair";
  }
  if (!has(j, "fighters") || !j.at("fighters").is_array()) bad("fight.fighters must be an array.");
  for (const auto& e : j.at("fighters")) f.fighters.push_back(parseEntry(e));
  if (!has(j, "arena")) bad("fight.arena is required.");
  f.arena = parseArena(j.at("arena"));
  if (!has(j, "rounds") || !j.at("rounds").is_array()) bad("fight.rounds must be an array.");
  for (const auto& r : j.at("rounds")) f.rounds.push_back(parseRound(r, "round"));
  if (has(j, "final")) f.final = parseClaims(j.at("final"), "final");
  return f;
}

Json readJson(const std::filesystem::path& p) {
  std::ifstream in(p, std::ios::binary);
  if (!in) bad("ENOENT: no such file or directory, open '" + p.string() + "'");
  std::stringstream ss;
  ss << in.rdbuf();
  try {
    return Json::parse(ss.str());
  } catch (const nlohmann::json::parse_error& e) {
    bad(p.string() + ": " + e.what());
  }
}

// Node's path.resolve(base, ref): an absolute ref wins; otherwise it's joined to base.
std::filesystem::path resolvePath(const std::filesystem::path& base, const std::string& ref) {
  const std::filesystem::path r(ref);
  return (r.is_absolute() ? r : base / r).lexically_normal();
}

// ---------- space ----------

const char* const kLevers[] = {"walk", "forwardDash", "backDash", "sidestep", "run", "air", "burst", "acceleration", "range", "pushback"};

MovementRatings parseMovementRatings(const Json& j, const std::string& ctx) {
  obj(j, ctx);
  MovementRatings r;
  if (has(j, "ratings")) for (const auto& [k, v] : obj(j.at("ratings"), ctx + ".ratings").items()) {
    bool known = false;
    for (const char* l : kLevers) if (k == l) known = true;
    if (!known) bad(ctx + ".ratings: unknown lever \"" + k + "\".");
    r.values.set(k, toInt(v, ctx + ".ratings." + k));
  }
  r.provisional = strList(j, "provisional", ctx);
  if (has(j, "overrides")) for (const auto& [k, v] : obj(j.at("overrides"), ctx + ".overrides").items()) {
    const auto& keys = movementOverrideKeys();
    if (std::find(keys.begin(), keys.end(), k) == keys.end()) bad(ctx + ".overrides: unknown field \"" + k + "\".");
    r.overrides.set(k, toFixed(v, ctx + ".overrides." + k));
  }
  return r;
}

MovementBaseline parseMovementBaseline(const Json& j) {
  const std::string ctx = "rules.space";
  obj(j, ctx);
  MovementBaseline b;
  auto i = [&](const char* k, Int& out) { if (auto v = optInt(j, k, ctx)) out = *v; };
  auto f = [&](const char* k, Fixed& out) { if (auto v = optFixed(j, k, ctx)) out = *v; };
  i("mmPerWidth", b.mmPerWidth); i("bodyRadius", b.bodyRadius); i("clearance", b.clearance);
  i("ratingBase", b.ratingBase); i("ratingPerPoint", b.ratingPerPoint);
  f("walkForward", b.walkForward); f("walkBack", b.walkBack); f("run", b.run); f("airDrift", b.airDrift);
  i("sidestepDistance", b.sidestepDistance); f("sidestepSpeed", b.sidestepSpeed);
  i("forwardDashDistance", b.forwardDashDistance); f("forwardDashSpeed", b.forwardDashSpeed);
  i("backDashDistance", b.backDashDistance); f("backDashSpeed", b.backDashSpeed);
  f("burstFrames", b.burstFrames); i("accelerationFrames", b.accelerationFrames);
  i("lightExtension", b.lightExtension); i("heavyExtension", b.heavyExtension); i("throwExtension", b.throwExtension);
  i("pushback", b.pushback); i("spentDashPercent", b.spentDashPercent); i("dashCancelPercent", b.dashCancelPercent); i("arenaCross", b.arenaCross);
  return b;
}

Point parsePoint(const Json& j, const std::string& ctx) {
  if (j.is_array() && j.size() == 2) return Point{toInt(j[0], ctx + "[0]"), toInt(j[1], ctx + "[1]")};
  return Point{reqInt(j, "x", ctx), reqInt(j, "y", ctx)};
}

}  // namespace

Map parseMap(const Json& j) {
  const std::string ctx = "map";
  obj(j, ctx);
  Map m;
  m.name = optStr(j, "name", ctx).value_or("");
  m.cellSize = optInt(j, "cellSize", ctx).value_or(2000);
  if (m.cellSize <= 0) bad("map.cellSize must be positive.");
  if (has(j, "origin")) m.origin = parsePoint(j.at("origin"), ctx + ".origin");
  m.cols = reqInt(j, "cols", ctx);
  m.rows = reqInt(j, "rows", ctx);
  if (m.cols <= 0 || m.rows <= 0) bad("map.cols and map.rows must be positive.");
  if (m.cols * m.cellSize > kMaxMapSpan || m.rows * m.cellSize > kMaxMapSpan)
    bad("map is larger than " + std::to_string(kMaxMapSpan / 1000) + " m across; the integer geometry doesn't support that yet.");
  if (!has(j, "materials")) bad("map.materials is required.");
  for (const auto& [k, v] : obj(j.at("materials"), ctx + ".materials").items()) m.materials.set(k, toInt(v, ctx + ".materials." + k));
  if (has(j, "strata")) for (const auto& v : j.at("strata")) m.strata.push_back(toInt(v, ctx + ".strata[]"));
  else m.strata = {2, 3, 5, 8, 13};
  if (has(j, "craterRadius")) for (const auto& v : j.at("craterRadius")) m.craterRadius.emplace_back(toInt(v.at(0), ctx + ".craterRadius"), toInt(v.at(1), ctx + ".craterRadius"));
  else m.craterRadius = {{1, 0}, {3, 1}, {1000, 2}};
  const std::string def = reqStr(j, "defaultMaterial", ctx);
  if (!m.materials.contains(def)) bad("map.defaultMaterial \"" + def + "\" isn't in map.materials.");
  m.cells.assign(static_cast<std::size_t>(m.cols * m.rows), Cell{def, 1, 0, false});
  if (has(j, "cells")) for (const auto& c : j.at("cells")) {
    Cell* cell = m.cellAt(reqInt(c, "col", ctx + ".cells[]"), reqInt(c, "row", ctx + ".cells[]"));
    if (!cell) bad("map.cells[] is outside the grid.");
    if (auto mat = optStr(c, "material", ctx + ".cells[]")) {
      if (!m.materials.contains(*mat)) bad("map.cells[]: unknown material \"" + *mat + "\".");
      cell->material = *mat;
    }
    if (auto layer = optInt(c, "layer", ctx + ".cells[]")) cell->layer = *layer;
    if (auto cracks = optInt(c, "cracks", ctx + ".cells[]")) cell->cracks = *cracks;
  }
  if (!has(j, "edge")) bad("map.edge is required.");
  const Json& e = j.at("edge");
  if (has(e, "circle")) {
    const Json& c = e.at("circle");
    m.edgeCircle = Circle{Point{reqInt(c, "x", ctx + ".edge.circle"), reqInt(c, "y", ctx + ".edge.circle")}, reqInt(c, "r", ctx + ".edge.circle"), "edge"};
  } else if (has(e, "polygon")) {
    for (const auto& p : e.at("polygon")) m.edgePolygon.push_back(parsePoint(p, ctx + ".edge.polygon[]"));
    if (m.edgePolygon.size() < 3) bad("map.edge.polygon needs at least 3 points.");
  } else bad("map.edge needs a circle or a polygon.");
  if (has(j, "walls")) for (const auto& w : j.at("walls"))
    m.walls.push_back(Segment{parsePoint(w.at("a"), ctx + ".walls[].a"), parsePoint(w.at("b"), ctx + ".walls[].b"), optStr(w, "id", ctx).value_or("")});
  if (has(j, "columns")) for (const auto& c : j.at("columns"))
    m.columns.push_back(Circle{Point{reqInt(c, "x", ctx + ".columns[]"), reqInt(c, "y", ctx + ".columns[]")}, reqInt(c, "r", ctx + ".columns[]"), optStr(c, "id", ctx).value_or("")});
  if (has(j, "starts")) for (const auto& [k, v] : j.at("starts").items()) m.starts.set(k, parsePoint(v, ctx + ".starts." + k));
  if (has(j, "sections")) for (const auto& [k, v] : j.at("sections").items()) {
    const Int col = reqInt(v, "col", ctx + ".sections." + k), row = reqInt(v, "row", ctx + ".sections." + k);
    if (!m.cellAt(col, row)) bad("map.sections." + k + " is outside the grid.");
    m.sections.set(k, std::make_pair(col, row));
  }
  for (const auto& [k, p] : m.starts) if (!inside(m, p)) bad("map.starts." + k + " is outside the arena edge.");
  return m;
}

Map loadMap(const std::filesystem::path& p) { return parseMap(readJson(p)); }

Kit parseKit(const Json& j) {
  obj(j, "kit");
  Kit k;
  k.id = reqStr(j, "id", "kit");
  const std::string ctx = "kit " + k.id;
  k.character = reqStr(j, "character", ctx);
  k.status = optStr(j, "status", ctx).value_or("");
  k.archetypes = strList(j, "archetypes", ctx);
  if (has(j, "systems")) {
    if (!j.at("systems").is_array()) bad(ctx + ".systems: expected a list.");
    for (const auto& s : j.at("systems")) {
      if (!s.is_object() || !has(s, "name") || !s.at("name").is_string()) bad(ctx + ".systems: each needs a name.");
      k.systems.push_back({s.at("name").get<std::string>(), optInt(s, "tier", ctx + ".systems").value_or(0)});
    }
  }
  if (has(j, "health")) k.healthMax = optInt(j.at("health"), "max", ctx + ".health").value_or(0);
  if (has(j, "guard")) k.guardMax = optInt(j.at("guard"), "max", ctx + ".guard").value_or(0);
  k.resources = parseResources(j, "resources", ctx);
  if (has(j, "layers")) for (const auto& l : j.at("layers")) {
    Layer layer;
    layer.level = reqInt(l, "level", ctx + ".layers[]");
    layer.resource = reqStr(l, "resource", ctx + ".layers[]");
    layer.threshold = reqInt(l, "threshold", ctx + ".layers[]");
    layer.minTier = reqInt(l, "minTier", ctx + ".layers[]");
    layer.damageBonus = optFixed(l, "damageBonus", ctx + ".layers[]").value_or(Fixed{});
    layer.armourRemovedFrom = strList(l, "armourRemovedFrom", ctx + ".layers[]");
    k.layers.push_back(std::move(layer));
  }
  if (has(j, "respawn")) {
    const Json& r = j.at("respawn");
    Respawn rs;
    rs.minTier = reqInt(r, "minTier", ctx + ".respawn");
    rs.input = optStr(r, "input", ctx + ".respawn").value_or("");
    if (has(r, "restores")) {
      rs.restoresHealth = reqInt(r.at("restores"), "health", ctx + ".respawn.restores");
      rs.restoresGuard = optInt(r.at("restores"), "guard", ctx + ".respawn.restores");
      rs.restoresExhaustion = optInt(r.at("restores"), "exhaustion", ctx + ".respawn.restores");
    }
    k.respawn = rs;
  }
  if (has(j, "mimesis")) {
    const Json& x = j.at("mimesis");
    Mimesis mm;
    mm.input = reqStr(x, "input", ctx + ".mimesis");
    mm.startupPenalty = optInt(x, "startupPenalty", ctx + ".mimesis").value_or(0);
    const auto on = strList(x, "storeOn", ctx + ".mimesis");
    if (!on.empty()) {
      mm.onWhiffPunish = std::find(on.begin(), on.end(), "whiffPunish") != on.end();
      mm.onPerfectGuard = std::find(on.begin(), on.end(), "perfectGuard") != on.end();
    }
    k.mimesis = mm;
  }
  if (has(j, "koByHits")) {
    const Json& x = j.at("koByHits");
    k.koByHits = KoByHits{reqInt(x, "conversion", ctx + ".koByHits"), reqInt(x, "normal", ctx + ".koByHits"), optStr(x, "label", ctx + ".koByHits")};
  }
  if (has(j, "states")) for (const auto& [sid, s] : j.at("states").items()) {
    const std::string sctx = ctx + ".states." + sid;
    KitState st;
    st.name = reqStr(s, "name", sctx);
    if (has(s, "costPerUse")) {
      const Json& c = s.at("costPerUse");
      st.costPerUse = KitState::CostPerUse{reqStr(c, "prefix", sctx), reqStr(c, "resource", sctx), reqInt(c, "amount", sctx)};
    }
    if (has(s, "exitBelow")) st.exitBelow = KitState::ResourceAmount{reqStr(s.at("exitBelow"), "resource", sctx), reqInt(s.at("exitBelow"), "amount", sctx)};
    if (has(s, "drainPerSecond")) st.drainPerSecond = KitState::ResourceAmount{reqStr(s.at("drainPerSecond"), "resource", sctx), reqInt(s.at("drainPerSecond"), "amount", sctx)};
    st.aoe = flag(s, "aoe");
    st.maxFrames = optInt(s, "maxFrames", sctx);
    st.endsOnMovement = flag(s, "endsOnMovement");
    st.endsOnHitStates = strList(s, "endsOnHitStates", sctx);
    st.reflectGuardOnBlock = flag(s, "reflectGuardOnBlock");
    st.guarding = flag(s, "guarding");
    st.exhaustionPerSecond = optInt(s, "exhaustionPerSecond", sctx);
    st.blocksFree = flag(s, "blocksFree");
    if (has(s, "enhances")) for (const auto& [input, e] : s.at("enhances").items()) {
      KitState::Enhance en;
      en.damagePercent = optInt(e, "damagePercent", sctx + ".enhances").value_or(100);
      en.koAsConversion = flag(e, "koAsConversion");
      st.enhances.set(input, en);
    }
    k.states.set(sid, std::move(st));
  }
  if (has(j, "inflicts")) for (const auto& i : j.at("inflicts")) {
    Inflict inf;
    inf.key = reqStr(i, "key", ctx + ".inflicts[]");
    inf.label = reqStr(i, "label", ctx + ".inflicts[]");
    inf.on = reqStr(i, "on", ctx + ".inflicts[]");
    inf.amount = reqInt(i, "amount", ctx + ".inflicts[]");
    inf.max = reqInt(i, "max", ctx + ".inflicts[]");
    inf.startupPerStack = reqInt(i, "startupPerStack", ctx + ".inflicts[]");
    inf.doubledInState = optStr(i, "doubledInState", ctx + ".inflicts[]");
    inf.inputs = strList(i, "inputs", ctx + ".inflicts[]");
    inf.dormant = flag(i, "dormant");
    inf.clearsWhenSourceHit = flag(i, "clearsWhenSourceHit");
    inf.dormantClearFrames = optInt(i, "dormantClearFrames", ctx + ".inflicts[]");
    inf.countsAsCondition = flag(i, "countsAsCondition");
    if (inf.on != "grab" && inf.on != "hit") bad(ctx + ".inflicts[]: \"on\" must be \"grab\" or \"hit\".");
    k.inflicts.push_back(std::move(inf));
  }
  if (has(j, "whenHit")) {
    const Json& w = j.at("whenHit");
    k.whenHit = WhenHit{parseDrain(w.at("drain"), ctx + ".whenHit.drain"), optStr(w, "name", ctx + ".whenHit").value_or("")};
  }
  if (has(j, "zones")) for (const auto& [zid, z] : j.at("zones").items()) {
    const std::string zctx = ctx + ".zones." + zid;
    k.zones.set(zid, Zone{optStr(z, "name", zctx).value_or(zid), reqInt(z, "frames", zctx), reqInt(z, "guardPercentPerSecond", zctx), optInt(z, "widths", zctx).value_or(0)});
  }
  if (has(j, "citation")) {
    const Json& c = j.at("citation");
    k.citation = Citation{reqInt(c, "frames", ctx + ".citation"), optInt(c, "amount", ctx + ".citation").value_or(1), flag(c, "doubledIfConditioned")};
  }
  if (has(j, "noRest")) {
    const Json& n = j.at("noRest");
    k.noRest = NoRest{optStr(n, "name", ctx + ".noRest").value_or("no rest"), reqInt(n, "exchanges", ctx + ".noRest")};
  }
  if (has(j, "cycle")) {
    const Json& c = j.at("cycle");
    obj(c, ctx + ".cycle");
    const std::string cctx = ctx + ".cycle";
    Cycle cy;
    if (!has(c, "seasons") || !c.at("seasons").is_array() || c.at("seasons").empty()) bad(cctx + ".seasons needs at least one season.");
    for (const auto& s : c.at("seasons")) {
      Season se;
      se.id = reqStr(s, "id", cctx + ".seasons[]");
      if (!k.states.contains(se.id)) bad(cctx + ".seasons: \"" + se.id + "\" isn't one of the kit's states.");
      se.minTier = reqInt(s, "minTier", cctx + ".seasons[]");
      if (has(s, "burst")) {
        const Json& b = s.at("burst");
        const std::string bctx = cctx + "." + se.id + ".burst";
        se.burst = SeedBurst{optInt(b, "minTier", bctx).value_or(0), optInt(b, "damage", bctx).value_or(0), optInt(b, "guardDamage", bctx).value_or(0),
                             optInt(b, "heal", bctx).value_or(0), optInt(b, "guardHeal", bctx).value_or(0)};
      }
      cy.seasons.push_back(std::move(se));
    }
    cy.guardCost = reqInt(c, "guardCost", cctx);
    cy.exhaustion = optInt(c, "exhaustion", cctx).value_or(0);
    const Json& sd = c.at("seeds");
    cy.seedCap = reqInt(sd, "cap", cctx + ".seeds");
    cy.armFrames = reqInt(sd, "armFrames", cctx + ".seeds");
    cy.floorFrames = reqInt(sd, "floorFrames", cctx + ".seeds");
    cy.bodyFrames = reqInt(sd, "bodyFrames", cctx + ".seeds");
    cy.fuseFrames = optInt(sd, "fuseFrames", cctx + ".seeds").value_or(0);
    cy.dormantIn = optStr(sd, "dormantIn", cctx + ".seeds").value_or("");
    cy.persistTier = optInt(sd, "persistTier", cctx + ".seeds").value_or(0);
    k.cycle = std::move(cy);
  }
  if (!has(j, "moves") || !j.at("moves").is_array()) bad("Kit for \"" + k.id + "\" has no moves array.");
  for (const auto& m : j.at("moves")) k.moves.push_back(parseMove(m, ctx + " move"));
  if (has(j, "movement")) {
    k.movement = parseMovementRatings(j.at("movement"), ctx + ".movement");
    if (has(j.at("movement"), "tiers")) for (const auto& t : j.at("movement").at("tiers")) {
      const std::string tctx = ctx + ".movement.tiers[]";
      const Int minTier = reqInt(t, "minTier", tctx);
      const MovementRatings tr = parseMovementRatings(Json{{"ratings", t.contains("ratings") ? t.at("ratings") : Json::object()}}, tctx);
      k.movementTiers.emplace_back(minTier, tr.values);
    }
  }
  return k;
}

Rules parseRules(const Json& j) {
  obj(j, "rules");
  Rules r;
  if (!has(j, "conversionMultiplier")) bad("rules.conversionMultiplier is required.");
  r.conversionMultiplier = toFixed(j.at("conversionMultiplier"), "rules.conversionMultiplier");
  if (auto dr = optStr(j, "damageRounding", "rules")) {
    if (*dr != "down" && *dr != "halfUp") bad("rules.damageRounding must be \"down\" or \"halfUp\".");
    r.damageRoundsDown = *dr == "down";
  }
  if (has(j, "states")) for (const auto& [id, s] : j.at("states").items()) {
    StateRule st;
    st.window = optInt(s, "window", "rules.states." + id);
    st.convertible = flag(s, "convertible");
    st.rangeGated = optBool(s, "rangeGated");
    st.carryRange = optFixed(s, "carryRange", "rules.states." + id);
    st.followUpFrames = optInt(s, "followUpFrames", "rules.states." + id);
    r.states.set(id, st);
  }
  if (has(j, "terminal")) for (const auto& [id, t] : j.at("terminal").items()) r.terminal.set(id, Terminal{reqInt(t, "advantage", "rules.terminal." + id), flag(t, "quickRise")});
  if (!has(j, "perfectGuard")) bad("rules.perfectGuard is required.");
  r.perfectGuardDamage = reqInt(j.at("perfectGuard"), "guardDamage", "rules.perfectGuard");
  if (has(j, "presses")) {
    const Json& rj = j.at("presses");
    Rules::Presses rec;
    rec.hitPressPercent = reqInt(rj, "hitPressPercent", "rules.presses");
    rec.mashFrames = reqInt(rj, "mashFrames", "rules.presses");
    r.presses = rec;
  }
  if (!has(j, "guardBreak")) bad("rules.guardBreak is required.");
  r.guardBreakState = reqStr(j.at("guardBreak"), "state", "rules.guardBreak");
  r.guardBreakRefill = reqInt(j.at("guardBreak"), "refill", "rules.guardBreak");
  r.guardRegenPerSecond = optInt(j, "guardRegenPerSecond", "rules");
  if (has(j, "guardRegen")) {
    const Json& g = j.at("guardRegen");
    r.guardRegenPerSecond = optInt(g, "perSecond", "rules.guardRegen");
    r.guardRegenAfterFrames = optInt(g, "afterFrames", "rules.guardRegen");
    r.guardRegenProvisional = flag(g, "provisional");
  }
  if (has(j, "recovery")) {
    r.recoveryHealthCap = optInt(j.at("recovery"), "maxHealthBetweenRounds", "rules.recovery");
    r.recoveryLimbCap = optInt(j.at("recovery"), "maxLimbBetweenRounds", "rules.recovery");
  }
  if (has(j, "armour")) {
    r.armourDamagePercent = optInt(j.at("armour"), "damagePercent", "rules.armour");
    r.armourDamageRecoverable = flag(j.at("armour"), "recoverable");
    r.armourProvisional = flag(j.at("armour"), "provisional");
  }
  r.multipleAttackersIndependent = optStr(j, "multipleAttackers", "rules") == std::optional<std::string>("independent");
  r.craterBounceStillBounces = flag(j, "craterBounceStillBounces");
  r.recoveryPenaltyAffectsAdvantage = flag(j, "recoveryPenaltyAffectsAdvantage");
  if (!has(j, "exhaustion")) bad("rules.exhaustion is required.");
  const Json& ex = j.at("exhaustion");
  r.exhaustion.whiff = reqInt(ex, "whiff", "rules.exhaustion");
  r.exhaustion.blocked = reqInt(ex, "blocked", "rules.exhaustion");
  r.exhaustion.dash = reqInt(ex, "dash", "rules.exhaustion");
  r.exhaustion.restFrames = reqInt(ex, "restFrames", "rules.exhaustion");
  r.exhaustion.restDrainPerSecond = reqInt(ex, "restDrainPerSecond", "rules.exhaustion");
  r.exhaustion.interrupted = optInt(ex, "interrupted", "rules.exhaustion");
  r.exhaustion.parried = optInt(ex, "parried", "rules.exhaustion");
  if (!has(ex, "stages") || ex.at("stages").empty()) bad("rules.exhaustion.stages needs at least one stage.");
  for (const auto& s : ex.at("stages")) {
    Stage st;
    st.name = reqStr(s, "name", "rules.exhaustion.stages[]");
    st.min = reqInt(s, "min", "rules.exhaustion.stages[]");
    st.recovery = optInt(s, "recovery", "rules.exhaustion.stages[]");
    st.startup = optInt(s, "startup", "rules.exhaustion.stages[]");
    st.cannotAct = flag(s, "cannotAct");
    r.exhaustion.stages.push_back(std::move(st));
  }
  if (has(j, "space")) {
    r.movementBaseline = parseMovementBaseline(j.at("space"));
    r.movementProvisional = flag(j.at("space"), "provisional");
  }
  if (has(j, "movement")) for (const auto& [tok, m] : j.at("movement").items()) {
    Movement mv;
    mv.dash = optStr(m, "exhaustion", "rules.movement." + tok) == std::optional<std::string>("dash");
    mv.guarding = flag(m, "guarding");
    mv.landing = flag(m, "landing");
    mv.moves = flag(m, "moves");
    mv.travel = optStr(m, "travel", "rules.movement." + tok).value_or("");
    mv.distance = optInt(m, "distance", "rules.movement." + tok);
    mv.keepsDown = flag(m, "keepsDown");
    mv.falls = flag(m, "falls");
    if (has(m, "frames")) {
      const Json& fr = m.at("frames");
      if (fr.is_string()) {
        mv.framesFrom = fr.get<std::string>();
        if (mv.framesFrom != "forwardDash" && mv.framesFrom != "backDash" && mv.framesFrom != "sidestep")
          bad("rules.movement." + tok + ".frames: \"" + mv.framesFrom + "\" isn't forwardDash, backDash or sidestep.");
      } else mv.frames = optInt(m, "frames", "rules.movement." + tok);
    }
    r.movement.set(tok, mv);
  }
  if (has(j, "match")) {
    r.roundFrames = optInt(j.at("match"), "roundFrames", "rules.match");
    r.startDistance = optInt(j.at("match"), "startDistance", "rules.match");
  }
  if (has(j, "tracking")) r.trackingRoles = strList(j.at("tracking"), "roles", "rules.tracking");
  if (has(j, "parry")) r.parryCatchWindow = optInt(j.at("parry"), "catchWindow", "rules.parry");
  if (has(j, "throwBreak")) {
    const Json& t = j.at("throwBreak");
    ThrowBreak tb;
    tb.earliest = optInt(t, "earliestFrame", "rules.throwBreak").value_or(tb.earliest);
    tb.latest = optInt(t, "latestFrame", "rules.throwBreak").value_or(tb.latest);
    tb.neutral = optInt(t, "neutralFrame", "rules.throwBreak").value_or(tb.neutral);
    if (has(t, "mustMatch")) tb.mustMatch = flag(t, "mustMatch");
    r.throwBreak = tb;
  }
  if (has(j, "clash")) r.clashExhaustion = optInt(j.at("clash"), "exhaustion", "rules.clash");
  if (has(j, "oki")) r.groundHitInputs = strList(j.at("oki"), "groundHitInputs", "rules.oki");
  if (has(j, "conditions")) for (const auto& [cid, c] : obj(j.at("conditions"), "rules.conditions").items()) {
    const std::string cctx = "rules.conditions." + cid;
    if (cid == "countExcludes") { r.conditionCountExcludes = strList(j.at("conditions"), "countExcludes", "rules.conditions"); continue; }
    if (!c.is_object()) continue;
    ConditionRule cr;
    cr.doublesNext = flag(c, "doublesNext");
    cr.placedOn = optStr(c, "placedOn", cctx);
    cr.needsConditions = optInt(c, "needsConditions", cctx).value_or(0);
    cr.disables = strList(c, "disables", cctx);
    cr.clearsOnCleanHit = flag(c, "clearsOnCleanHit");
    cr.clearsWhenFull = flag(c, "clearsWhenFull");
    cr.clearsOnUse = flag(c, "clearsOnUse");
    cr.clearsAtRoundEnd = flag(c, "clearsAtRoundEnd");
    cr.recoveryPerStack = optInt(c, "recoveryPerStack", cctx).value_or(0);
    cr.healthPerSecond = optInt(c, "healthPerSecond", cctx).value_or(0);
    cr.lastsFrames = optInt(c, "lastsFrames", cctx).value_or(0);
    cr.frames = optInt(c, "frames", cctx);
    r.conditions.set(cid, cr);
  }
  if (has(j, "clock")) {
    const Json& c = j.at("clock");
    const std::string ctx = "rules.clock";
    r.clock.defined = true;
    r.clock.provisional = flag(c, "provisional");
    r.clock.activeFrames = reqInt(c, "activeFrames", ctx);
    r.clock.recovery = intMap(c, "recovery", ctx);
    r.clock.stateMoveFrames = reqInt(c, "stateMoveFrames", ctx);
    r.clock.neutralOnly = flag(c, "neutralOnly");
    if (has(c, "collapse")) {
      r.clock.haltedFrames = reqInt(c.at("collapse"), "frames", ctx + ".collapse");
      r.clock.collapseReturnsTo = reqInt(c.at("collapse"), "returnsTo", ctx + ".collapse");
    }
  }
  return r;
}

Loaded resolveFight(const Json& fightJson, const std::filesystem::path& base, const std::optional<std::string>& rulesOverride) {
  Loaded out;
  out.fight = parseFight(fightJson);
  if (rulesOverride) out.rules = parseRules(readJson(resolvePath(base, *rulesOverride)));
  else if (has(fightJson, "rules") && fightJson.at("rules").is_string()) out.rules = parseRules(readJson(resolvePath(base, fightJson.at("rules").get<std::string>())));
  else if (has(fightJson, "rules") && fightJson.at("rules").is_object()) out.rules = parseRules(fightJson.at("rules"));
  else bad("Fight \"" + out.fight.id + "\" doesn't name a rules file.");
  for (const auto& e : fightJson.at("fighters")) {
    const std::string id = e.at("id").get<std::string>();
    if (!has(e, "kit")) bad("Fighter \"" + id + "\" has no kit.");
    const Json& k = e.at("kit");
    Json kitJson = k.is_string() ? readJson(resolvePath(base, k.get<std::string>())) : k;
    if (!has(kitJson, "moves") || !kitJson.at("moves").is_array()) bad("Kit for \"" + id + "\" has no moves array.");
    out.kits.set(id, parseKit(kitJson));
  }
  return out;
}

Loaded loadFight(const std::filesystem::path& fightPath, const std::optional<std::string>& rulesOverride) {
  const Json fight = readJson(fightPath);
  const std::filesystem::path base = std::filesystem::absolute(fightPath).parent_path();
  return resolveFight(fight, base, rulesOverride);
}

}  // namespace ub

namespace ub {

Profile parseProfile(const Json& j) {
  const std::string ctx = "profile";
  obj(j, ctx);
  Profile p;
  p.id = reqStr(j, "id", ctx);
  p.style = optStr(j, "style", ctx).value_or("");
  auto weights = [&](const char* key) {
    OrderedMap<Int> m;
    if (has(j, key)) for (const auto& [k, v] : obj(j.at(key), ctx + "." + key).items()) m.set(k, toInt(v, ctx + "." + key + "." + k));
    return m;
  };
  p.neutral = weights("neutral");
  p.plus = weights("plus");
  p.minus = weights("minus");
  p.inStance = weights("inStance");
  p.outranged = weights("outranged");
  p.outranging = weights("outranging");
  p.reactRate = std::clamp<Int>(optInt(j, "reactRate", ctx).value_or(0), 0, 100);
  p.moves = weights("moves");
  p.roles = weights("roles");
  p.punishRate = optInt(j, "punishRate", ctx).value_or(100);
  p.perfectGuardRate = optInt(j, "perfectGuardRate", ctx).value_or(0);
  p.timedPressRate = std::clamp<Int>(optInt(j, "timedPressRate", ctx).value_or(10), 0, 100);
  p.mashGap = std::max<Int>(1, optInt(j, "mashGap", ctx).value_or(4));
  p.overpressRate = std::clamp<Int>(optInt(j, "overpressRate", ctx).value_or(25), 0, 100);
  p.mashRate = std::clamp<Int>(optInt(j, "mashRate", ctx).value_or(100), 0, 100);
  p.quickRiseRate = optInt(j, "quickRiseRate", ctx).value_or(100);
  p.oki = weights("oki");
  p.okiAttack = weights("okiAttack");
  p.breakRate = optInt(j, "breakRate", ctx).value_or(0);
  p.breakRead = optInt(j, "breakRead", ctx).value_or(34);
  p.reactionFrames = optInt(j, "reactionFrames", ctx).value_or(12);
  p.reactionSpread = optInt(j, "reactionSpread", ctx).value_or(6);
  p.adapt = std::clamp<Int>(optInt(j, "adapt", ctx).value_or(50), 0, 100);
  p.readAfter = std::max<Int>(1, optInt(j, "readAfter", ctx).value_or(20));
  return p;
}

Json stepToJson(const Step& s) {
  Json o = Json::object();
  if (const Int* n = std::get_if<Int>(&s.n)) o["n"] = *n;
  else o["n"] = std::get<std::string>(s.n);
  if (s.actor) o["actor"] = *s.actor;
  o["input"] = s.input;
  if (s.target) o["target"] = *s.target;
  if (s.interrupts) o["interrupts"] = true;
  static const char* names[] = {"hit", "block", "perfect-guard", "whiff", "absorbed", "interrupted", "clash", "broken"};
  if (s.outcome) o["outcome"] = names[static_cast<int>(*s.outcome)];
  if (s.resolves) o["resolves"] = names[static_cast<int>(*s.resolves)];
  if (s.resolvesFor) o["resolvesFor"] = *s.resolvesFor;
  if (s.conversion) o["conversion"] = true;
  if (s.counterHit) o["counterHit"] = true;
  if (s.mash) o["mash"] = s.mash;
  if (s.overpress) o["overpress"] = true;
  if (s.timedBlock) o["timedBlock"] = true;
  if (s.hitPress) o["hitPress"] = true;
  if (s.breakFrame) o["breakFrame"] = *s.breakFrame;
  if (s.wait) o["wait"] = *s.wait;
  if (s.delay) o["delay"] = *s.delay;
  if (s.breakInput) o["breakInput"] = *s.breakInput;
  if (s.env && s.env->section) o["env"] = Json{{"section", *s.env->section}};
  if (s.note) o["note"] = *s.note;
  return o;
}

}  // namespace ub
