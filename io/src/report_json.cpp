// Report → JSON, matching `JSON.stringify(report, null, 2)` from the TypeScript CLI byte for byte:
// the same key order, `undefined` keys left out, and `null` where the TS writes null.

#include <algorithm>

#include "unbounded/io.hpp"

namespace ub {
namespace {

Json stepJson(const StepN& n) {
  if (const Int* i = std::get_if<Int>(&n)) return *i;
  return std::get<std::string>(n);
}

Json intMapJson(const OrderedMap<Int>& m) {
  Json o = Json::object();
  for (const auto& [k, v] : m) o[k] = v;
  return o;
}

Json strList(const std::vector<std::string>& v) {
  Json a = Json::array();
  for (const auto& s : v) a.push_back(s);
  return a;
}

Json issueJson(const Issue& i) {
  Json o = Json::object();
  o["severity"] = i.error ? "error" : "warning";
  o["code"] = issueCodeName(i.code);
  o["round"] = i.round;
  o["roundName"] = i.roundName;
  if (i.step) o["step"] = stepJson(*i.step);
  if (i.actor) o["actor"] = *i.actor;
  if (i.input) o["input"] = *i.input;
  if (i.inferred) o["inferred"] = true;
  o["message"] = i.message;
  return o;
}

Json snapshotJson(const Snapshot& s) {
  Json o = Json::object();
  o["name"] = s.name;
  if (s.group) o["group"] = *s.group;
  o["tier"] = s.tier;
  o["ko"] = s.ko;
  o["inStates"] = strList(s.inStates);
  o["stacks"] = intMapJson(s.stacks);
  o["health"] = s.health;
  o["guard"] = s.guard;
  o["exhaustion"] = s.exhaustion;
  o["resources"] = intMapJson(s.resources);
  o["layer"] = s.layer;
  o["conditions"] = strList(s.conditions);
  o["state"] = s.state ? Json(*s.state) : Json(nullptr);
  o["adv"] = s.adv ? Json(*s.adv) : Json(nullptr);
  if (!s.advVs.empty()) o["advVs"] = intMapJson(s.advVs);
  if (!s.distVs.empty()) o["distVs"] = intMapJson(s.distVs);
  if (!s.marks.empty()) o["marks"] = strList(s.marks);
  return o;
}

Json snapshotsJson(const OrderedMap<Snapshot>& m) {
  Json o = Json::object();
  for (const auto& [id, s] : m) o[id] = snapshotJson(s);
  return o;
}

// Writes an object's keys in input order. `emit` writes a known key and returns false if it has no
// value to write; unknown input keys are copied back as they were. `extra` lists known keys that the
// validator may have added (they go at the end, as JS assignment to a new key does).
template <class EmitFn>
Json ordered(const KeyOrder& order, EmitFn emit, std::initializer_list<const char*> extra) {
  Json o = Json::object();
  for (const auto& k : order.keys) {
    bool unknown = false;
    for (const auto& [uk, raw] : order.unknown) if (uk == k) { o[k] = Json::parse(raw); unknown = true; break; }
    if (!unknown) emit(o, k);
  }
  for (const char* k : extra) if (!o.contains(k)) emit(o, k);
  return o;
}

Json lipJson(const Lip& l) {
  if (l.kind == Lip::Kind::List) return strList(l.list);
  Json o = Json::object();
  for (const auto& [layer, walls] : l.byLayer) o[layer] = strList(walls);
  return o;
}

Json arenaJson(const Arena& a) {
  return ordered(a.order, [&](Json& o, const std::string& k) {
    if (k == "name") { if (a.name) o[k] = *a.name; else if (std::find(a.order.keys.begin(), a.order.keys.end(), k) != a.order.keys.end()) o[k] = nullptr; }
    else if (k == "strata") {
      Json arr = Json::array();
      for (const auto& s : a.strata) arr.push_back(ordered(s.order, [&](Json& so, const std::string& sk) {
        if (sk == "layer") so[sk] = s.layer;
        else if (sk == "crackLimit") so[sk] = s.crackLimit;
      }, {}));
      o[k] = arr;
    } else if (k == "sections") {
      Json secs = Json::object();
      for (const auto& [id, s] : a.sections) secs[id] = ordered(s.order, [&](Json& so, const std::string& sk) {
        if (sk == "layer") so[sk] = s.layer;
        else if (sk == "cracks") so[sk] = s.cracks;
        else if (sk == "state") {
          const bool inInput = std::find(s.order.keys.begin(), s.order.keys.end(), sk) != s.order.keys.end();
          if (s.state) so[sk] = *s.state; else if (inInput) so[sk] = nullptr;
        } else if (sk == "lip") {
          if (s.lip.kind != Lip::Kind::None) so[sk] = lipJson(s.lip);
          else so[sk] = nullptr;
        }
      }, {"state"});
      o[k] = secs;
    } else if (k == "walls") {
      if (!a.hasWalls) return;
      Json walls = Json::object();
      for (const auto& [id, w] : a.walls) walls[id] = ordered(w.order, [&](Json& wo, const std::string& wk) {
        if (wk == "state") wo[wk] = w.state;
      }, {"state"});
      o[k] = walls;
    }
  }, {"walls"});
}

}  // namespace

Json reportToJson(const Report& r) {
  Json o = Json::object();
  o["fight"] = r.fight;
  o["pass"] = r.pass;
  Json errors = Json::array(), warnings = Json::array();
  for (const auto& e : r.errors) errors.push_back(issueJson(e));
  for (const auto& w : r.warnings) warnings.push_back(issueJson(w));
  o["errors"] = errors;
  o["warnings"] = warnings;
  Json rounds = Json::array();
  for (const auto& rd : r.rounds) {
    Json ro = Json::object();
    ro["name"] = rd.name;
    Json rows = Json::array();
    for (const auto& row : rd.rows) {
      Json x = Json::object();
      x["round"] = row.round;
      x["step"] = stepJson(row.step);
      x["actor"] = row.actor;
      x["input"] = row.input;
      x["result"] = row.result;
      if (row.note) x["note"] = *row.note;
      if (row.inferred) x["inferred"] = *row.inferred;
      if (row.frame) x["frame"] = *row.frame;
      x["fighters"] = snapshotsJson(row.fighters);
      x["arena"] = row.arena;
      rows.push_back(std::move(x));
    }
    ro["rows"] = rows;
    if (rd.end) ro["end"] = *rd.end;
    ro["startArena"] = rd.startArena;
    rounds.push_back(std::move(ro));
  }
  o["rounds"] = rounds;
  o["start"] = snapshotsJson(r.start);
  o["final"] = snapshotsJson(r.final);
  o["arena"] = arenaJson(r.arena);
  return o;
}

std::string reportJsonText(const Report& r) { return reportToJson(r).dump(2); }

}  // namespace ub
