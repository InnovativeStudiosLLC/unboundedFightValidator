// Port of legacy-ts/src/markdown.ts: the Markdown report (--md), written to reports/*.md.

#include <algorithm>
#include <map>
#include <set>

#include "text_util.hpp"
#include "unbounded/io.hpp"

namespace ub {
namespace {

using namespace text;

struct Check { const char* label; std::vector<IssueCode> codes; };
const std::vector<Check>& checks() {
  static const std::vector<Check> c = {
      {"Every input exists in the kit", {IssueCode::UNKNOWN_MOVE}},
      {"Tier, requirements, Sky Step limit, throws, interrupts, KOs", {IssueCode::REQUIREMENT_UNMET}},
      {"Resource costs", {IssueCode::RESOURCE_BELOW_COST}},
      {"Arena state (sections, cracks, walls)", {IssueCode::ARENA_CONTRADICTION}},
      {"Startup and landing frames", {IssueCode::FRAME_MISMATCH}},
      {"Frame advantage", {IssueCode::ADVANTAGE_MISMATCH}},
      {"Ledger claims (health, guard, Exhaustion, resources, stacks)", {IssueCode::LEDGER_MISMATCH}},
      {"Follow-ups fit their windows", {IssueCode::WINDOW_MISS}},
      {"Every attack resolves", {IssueCode::UNRESOLVED_ATTACK}},
  };
  return c;
}

const char* stateWord(const std::string& s) {
  static const std::map<std::string, const char*> m = {
      {"softKD", "soft knockdown"}, {"hardKD", "hard knockdown"}, {"groundBounce", "ground bounce"}, {"wallSplat", "wall splat"},
      {"wallBreak", "wall break"}, {"crumple", "crumple"}, {"stagger", "stagger"}, {"launch", "launch"}, {"downed", "downed"}, {"latch", "latched"},
  };
  auto it = m.find(s);
  return it == m.end() ? nullptr : it->second;
}
std::string stateWordOr(const std::string& s) { const char* w = stateWord(s); return w ? w : s; }

std::string resWord(const std::string& k) {
  static const std::map<std::string, std::string> m = {{"stormCharge", "Storm"}, {"airConversions", "Air conv."}, {"gauge", "Gauge"}, {"momentum", "M"}, {"chronos", "Χρόνος"}};
  auto it = m.find(k);
  return it == m.end() ? upperFirst(k) : it->second;
}

std::string esc(const std::string& s) { return replaceAll(s, "|", "\\|"); }
std::string code(const std::string& s) {
  std::string t;
  for (char c : s) if (c != '`') t += c;
  return "`" + t + "`";
}

bool wordChar(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_'; }

// s.replace(/\b(softKD|hardKD|groundBounce|wallSplat|wallBreak|downed)\b/g, …). JS \b is ASCII-only,
// so a match is exactly a maximal run of ASCII word characters.
std::string words(const std::string& s) {
  static const std::set<std::string> keys = {"softKD", "hardKD", "groundBounce", "wallSplat", "wallBreak", "downed"};
  std::string out;
  std::size_t i = 0;
  while (i < s.size()) {
    if (!wordChar(s[i])) { out += s[i++]; continue; }
    std::size_t j = i;
    while (j < s.size() && wordChar(s[j])) ++j;
    const std::string run = s.substr(i, j - i);
    out += keys.count(run) ? std::string(stateWord(run)) : run;
    i = j;
  }
  return out;
}

std::string trim(const std::string& s) {
  auto ws = [](char c) { return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\f' || c == '\v'; };
  std::size_t b = 0, e = s.size();
  while (b < e && ws(s[b])) ++b;
  while (e > b && ws(s[e - 1])) --e;
  return s.substr(b, e - b);
}

std::vector<std::string> split(const std::string& s, const std::string& sep) {
  std::vector<std::string> out;
  std::size_t start = 0;
  while (true) {
    const std::size_t p = s.find(sep, start);
    out.push_back(s.substr(start, p == std::string::npos ? std::string::npos : p - start));
    if (p == std::string::npos) break;
    start = p + sep.size();
  }
  return out;
}

std::string where(const Issue& i) {
  if (i.round == 0) return "Whole fight";
  if (!i.step) return i.roundName;
  const std::string who = i.actor && !i.actor->empty() && *i.actor != "—" ? " " + *i.actor : "";
  const std::string input = i.input && !i.input->empty() && *i.input != "—" ? " " + code(*i.input) : "";
  return "#" + stepText(*i.step) + who + input + (i.inferred ? " ≈" : "");
}

// "f+1 blocked" on an f+1 row reads as "Blocked".
std::string resultText(const std::string& input, const std::string& result) {
  if (result.empty()) return "—";
  std::vector<std::string> tokens;
  for (const auto& t : split(input, ",")) tokens.push_back(trim(t));
  std::vector<std::string> parts;
  for (const auto& p : split(result, "; ")) {
    std::string kept = p;
    bool done = false;
    for (const auto& t : tokens) if (startsWith(p, t + " ")) { kept = p.substr(t.size() + 1); done = true; break; }
    if (!done && p == tokens.back()) kept = "";
    if (!kept.empty()) parts.push_back(kept);
  }
  const std::string t = replaceAll(join(parts, "; "), "; → ", " → ");
  return t.empty() ? "—" : esc(upperFirst(words(t)));
}

struct Col { bool group = false; std::string id, name, groupName; std::vector<std::string> ids; };

std::vector<Col> columns(const OrderedMap<Snapshot>& snap) {
  std::vector<Col> cols;
  for (const auto& [id, s] : snap) {
    if (s.group) {
      auto it = std::find_if(cols.begin(), cols.end(), [&](const Col& c) { return c.group && c.groupName == *s.group; });
      if (it == cols.end()) { Col c; c.group = true; c.groupName = *s.group; cols.push_back(c); it = cols.end() - 1; }
      it->ids.push_back(id);
    } else {
      Col c; c.id = id; c.name = s.name; cols.push_back(c);
    }
  }
  return cols;
}

bool contains(const std::vector<std::string>& v, const std::string& x) { return std::find(v.begin(), v.end(), x) != v.end(); }

std::string oneCell(const Snapshot& s, const Snapshot* prev) {
  auto b = [&](Int now, std::optional<Int> was) { return prev && (!was || now != *was) ? "**" + std::to_string(now) + "**" : std::to_string(now); };
  std::vector<std::string> parts = {join({b(s.health, prev ? std::optional<Int>(prev->health) : std::nullopt),
                                          b(s.guard, prev ? std::optional<Int>(prev->guard) : std::nullopt),
                                          b(s.exhaustion, prev ? std::optional<Int>(prev->exhaustion) : std::nullopt)}, " · ")};
  for (const auto& [k, v] : s.resources) {
    const Int* was = prev ? prev->resources.find(k) : nullptr;
    parts.push_back(resWord(k) + " " + b(v, was ? std::optional<Int>(*was) : std::nullopt));
  }
  for (const auto& [k, v] : s.stacks) {
    const Int* was = prev ? prev->stacks.find(k) : nullptr;
    parts.push_back(resWord(k) + " " + b(v, was ? std::optional<Int>(*was) : std::nullopt));
  }
  std::vector<std::string> tags;
  for (const auto& c : s.conditions) if (!prev || !contains(prev->conditions, c)) tags.push_back("now " + c);
  for (const auto& st : s.inStates) if (!prev || !contains(prev->inStates, st)) tags.push_back("enters " + st);
  if (prev) for (const auto& st : prev->inStates) if (!contains(s.inStates, st)) tags.push_back("leaves " + st);
  if (prev && s.tier != prev->tier) tags.push_back("Tier " + std::to_string(s.tier));
  if (s.layer && (!prev || s.layer != prev->layer)) tags.push_back("Layer " + std::to_string(s.layer));
  if (s.state && !s.state->empty()) tags.push_back(stateWordOr(*s.state));
  return join(parts, " · ") + (tags.empty() ? "" : " _" + join(tags, ", ") + "_");
}

std::string groupCell(const std::vector<std::string>& ids, const OrderedMap<Snapshot>& snap, const OrderedMap<Snapshot>* prev) {
  std::size_t out = 0, outBefore = 0;
  for (const auto& id : ids) if (snap.find(id)->ko) ++out;
  if (prev) { for (const auto& id : ids) if (prev->find(id)->ko) ++outBefore; }
  else outBefore = out;
  const std::string head = out != outBefore ? "**" + std::to_string(out) + " out**" : std::to_string(out) + " out";
  std::vector<std::string> notes;
  for (const auto& id : ids) {
    const Snapshot& s = *snap.find(id);
    const Snapshot* p = prev ? prev->find(id) : nullptr;
    if (s.ko && !(p && p->ko)) notes.push_back(s.name + " ✕");
    else if (!s.ko && s.state && !s.state->empty() && (!p || s.state != p->state)) notes.push_back(s.name + " " + stateWordOr(*s.state));
  }
  return notes.empty() ? head : head + " · " + join(notes, ", ");
}

std::string header(const Col& c) {
  if (c.group) return c.groupName + "<br><sub>out · changes</sub>";
  return c.name + "<br><sub>HP · Guard · Exh</sub>";
}

std::string summary(const Snapshot& s) {
  std::vector<std::string> parts = {"Tier " + std::to_string(s.tier), std::to_string(s.health) + " HP", std::to_string(s.guard) + " guard", std::to_string(s.exhaustion) + " Exh"};
  for (const auto& [k, v] : s.resources) parts.push_back(resWord(k) + " " + std::to_string(v));
  for (const auto& [k, v] : s.stacks) parts.push_back(resWord(k) + " " + std::to_string(v));
  for (const auto& c : s.conditions) parts.push_back(c);
  for (const auto& st : s.inStates) parts.push_back(st);
  if (s.layer) parts.push_back("Layer " + std::to_string(s.layer));
  if (s.ko) parts.push_back(s.state && !s.state->empty() ? *s.state : (s.state ? "" : "down"));
  return join(parts, " · ");
}

std::string groupSummary(const std::vector<std::string>& ids, const OrderedMap<Snapshot>& snap) {
  std::size_t out = 0;
  for (const auto& id : ids) if (snap.find(id)->ko) ++out;
  return std::to_string(ids.size()) + " total · " + std::to_string(out) + " out";
}

std::string errorKey(const Issue& e) { return std::to_string(e.round) + ":" + (e.step ? stepText(*e.step) : "-"); }

std::string rowLine(const LedgerRow& row, const std::vector<Col>& cols, const OrderedMap<Snapshot>& prev, const std::set<std::string>& errorSteps) {
  const std::string flag = errorSteps.count(std::to_string(row.round) + ":" + stepText(row.step)) ? "❌ " : "";
  const std::string inf = row.inferred.value_or(false) ? " ≈" : "";
  std::vector<std::string> cells;
  for (const auto& c : cols) cells.push_back(c.group ? groupCell(c.ids, row.fighters, &prev) : oneCell(*row.fighters.find(c.id), prev.find(c.id)));
  return "| " + flag + stepText(row.step) + inf + " | " + row.actor + " | " + (row.input == "—" ? "—" : code(row.input)) + " | " + resultText(row.input, row.result) + " | " +
         join(cells, " | ") + " | " + esc(row.note.value_or("")) + " |";
}

}  // namespace

std::string formatMarkdown(const Report& r, const Fight& fight, const std::string& checkedOn) {
  std::vector<std::string> out;
  const auto cols = columns(r.final);
  std::set<std::string> errorSteps;
  for (const auto& e : r.errors) if (e.step) errorSteps.insert(std::to_string(e.round) + ":" + stepText(*e.step));
  bool anyInferred = false;
  for (const auto& rd : r.rounds) for (const auto& x : rd.rows) if (x.inferred.value_or(false)) anyInferred = true;

  // ---- title ----
  out.push_back("# " + fight.title);
  std::vector<std::string> meta;
  if (fight.no) meta.push_back("Fight Ledger No. " + std::to_string(*fight.no));
  if (fight.sourceOutcome && !fight.sourceOutcome->empty()) meta.push_back("Outcome: " + *fight.sourceOutcome);
  if (fight.sourceUrl && !fight.sourceUrl->empty()) meta.push_back("[Notion](" + *fight.sourceUrl + ")");
  meta.push_back("Checked " + checkedOn);
  out.insert(out.end(), {"", join(meta, " · "), ""});
  if (fight.status == "DRAFT") out.insert(out.end(), {"> ⚠️ **DRAFT fixture.** " + fight.draftNote.value_or("Transcribed without beat tables."), ""});

  // ---- verdict ----
  std::vector<std::pair<IssueCode, std::size_t>> byCode;  // insertion order, like a JS Map
  for (const auto& e : r.errors) {
    auto it = std::find_if(byCode.begin(), byCode.end(), [&](const auto& p) { return p.first == e.code; });
    if (it == byCode.end()) byCode.emplace_back(e.code, 1); else ++it->second;
  }
  auto countOf = [&](IssueCode c) -> std::size_t {
    for (const auto& [k, n] : byCode) if (k == c) return n;
    return 0;
  };
  std::set<std::string> beats;
  for (const auto& e : r.errors) beats.insert(errorKey(e));
  const std::size_t illegalBeats = beats.size();
  if (r.pass) {
    out.push_back("> **✅ Legal.** Every beat checks out under the current kits" +
                  (r.warnings.empty() ? std::string() : ", with " + std::to_string(std::count_if(r.warnings.begin(), r.warnings.end(), [](const Issue& w) { return w.code != IssueCode::PROVISIONAL; })) + " open rule(s) noted below") + ".");
  } else {
    std::vector<std::string> kinds;
    for (const auto& [c, n] : byCode) {
      std::string label = issueCodeName(c);
      for (const auto& ch : checks()) if (std::find(ch.codes.begin(), ch.codes.end(), c) != ch.codes.end()) { label = ch.label; break; }
      kinds.push_back(label + " (" + std::to_string(n) + ")");
    }
    std::vector<std::string> clean;
    for (const auto& ch : checks()) {
      bool none = true, key = false;
      for (auto k : ch.codes) { if (countOf(k)) none = false; if (k == IssueCode::LEDGER_MISMATCH || k == IssueCode::ARENA_CONTRADICTION) key = true; }
      if (none && key) {
        std::string l = ch.label;
        for (auto& c : l) if (c >= 'A' && c <= 'Z') c = static_cast<char>(c + 32);
        clean.push_back(l);
      }
    }
    const bool one = illegalBeats == 1;
    out.push_back("> **❌ Not legal yet: " + std::to_string(illegalBeats) + " beat" + (one ? "" : "s") + " break" + (one ? "s" : "") + " the rules.** " + join(kinds, "; ") + ".");
    if (!clean.empty()) out.push_back("> Everything else checks out, including " + join(clean, " and ") + ".");
  }
  out.push_back("");

  // ---- checks ----
  out.insert(out.end(), {"| Check | Result |", "| --- | --- |"});
  for (const auto& ch : checks()) {
    std::size_t n = 0;
    for (auto k : ch.codes) n += countOf(k);
    out.push_back(std::string("| ") + ch.label + " | " + (n ? "❌ " + std::to_string(n) : std::string("✅")) + " |");
  }
  out.push_back("");

  // ---- problems ----
  if (!r.errors.empty()) {
    out.insert(out.end(), {"## Problems", ""});
    if (std::any_of(r.errors.begin(), r.errors.end(), [](const Issue& e) { return e.inferred; }))
      out.insert(out.end(), {"≈ = the beat's input was inferred from prose, so the problem may be in the transcription.", ""});
    out.insert(out.end(), {"| Beat | Phase | Problem |", "| --- | --- | --- |"});
    for (const auto& e : r.errors) {
      std::string msg = e.message;
      if (!msg.empty() && msg.back() == '.') msg.pop_back();
      out.push_back("| " + where(e) + " | " + e.roundName + " | " + esc(msg) + " |");
    }
    out.push_back("");
  }

  // ---- open rules, then provisional numbers ----
  std::vector<const Issue*> open, provisional;
  for (const auto& w : r.warnings) (w.code == IssueCode::PROVISIONAL ? provisional : open).push_back(&w);
  if (!open.empty()) {
    out.insert(out.end(), {"## Open rules", "", "Not errors. The rules don't define these yet, so the validator can't check them.", ""});
    for (const Issue* w : open) out.push_back("- **" + where(*w) + "**: " + w->message);
    out.push_back("");
  }
  if (!provisional.empty()) {
    out.insert(out.end(), {"## Provisional numbers", "", "Checked, but with numbers that are still placeholders. Tune them in Notion.", ""});
    for (const Issue* w : provisional) out.push_back("- **" + where(*w) + "**: " + w->message);
    out.push_back("");
  }

  // ---- start → end ----
  out.insert(out.end(), {"## Start → end", "", "| Fighter | Start | End |", "| --- | --- | --- |"});
  for (const auto& c : cols) {
    if (!c.group) out.push_back("| " + c.name + " | " + summary(*r.start.find(c.id)) + " | " + summary(*r.final.find(c.id)) + " |");
    else out.push_back("| " + c.groupName + " | " + groupSummary(c.ids, r.start) + " | " + groupSummary(c.ids, r.final) + " |");
  }
  if (!r.rounds.empty() && !r.rounds.back().rows.empty() && !r.rounds.back().rows.back().arena.empty())
    out.insert(out.end(), {"", "Arena at the end: " + r.rounds.back().rows.back().arena});
  out.push_back("");

  // ---- beat by beat ----
  out.insert(out.end(), {"## Beat by beat", "", std::string("Bold = changed on that beat. ❌ = a problem listed above.") + (anyInferred ? " ≈ = input inferred from prose." : ""), ""});
  const OrderedMap<Snapshot>* prev = &r.start;
  for (std::size_t ri = 0; ri < r.rounds.size(); ++ri) {
    const auto& round = r.rounds[ri];
    out.insert(out.end(), {"### " + std::to_string(ri + 1) + " · " + round.name, ""});
    std::vector<std::string> startBits;
    for (const auto& c : cols)
      startBits.push_back(c.group ? c.groupName + ": " + groupSummary(c.ids, *prev) : c.name + ": " + summary(*prev->find(c.id)));
    out.push_back("Start: " + join(startBits, " · ") + "  ");
    out.insert(out.end(), {"Arena: " + (round.startArena.empty() ? std::string("—") : round.startArena), ""});
    std::vector<std::string> headers, dashes;
    for (const auto& c : cols) { headers.push_back(header(c)); dashes.push_back("---"); }
    out.push_back("| # | Who | Input | Result | " + join(headers, " | ") + " | Note |");
    out.push_back("| --- | --- | --- | --- | " + join(dashes, " | ") + " | --- |");
    for (const auto& row : round.rows) {
      out.push_back(rowLine(row, cols, *prev, errorSteps));
      prev = &row.fighters;
    }
    out.push_back("");
    if (!round.rows.empty() && !round.rows.back().arena.empty() && round.rows.back().arena != round.startArena)
      out.insert(out.end(), {"Arena after: " + round.rows.back().arena, ""});
    if (round.end && !round.end->empty()) out.insert(out.end(), {"_" + *round.end + "_", ""});
  }

  return join(out, "\n");
}

}  // namespace ub
