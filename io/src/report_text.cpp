// Port of legacy-ts/src/report.ts: the plain-text report the CLI prints by default.

#include <algorithm>

#include "text_util.hpp"
#include "unbounded/io.hpp"

namespace ub {
namespace {

using namespace text;

std::string locBase(const Issue& i) {
  if (i.round == 0) return "fight";
  std::string s = "R" + std::to_string(i.round) + " " + i.roundName;
  if (i.step) s += " · #" + stepText(*i.step);
  if (i.actor && !i.actor->empty()) s += " " + *i.actor;
  if (i.input && !i.input->empty()) s += " " + *i.input;
  return s;
}
std::string loc(const Issue& i) { return (i.inferred ? "≈ " : "") + locBase(i); }

std::string cell(const Snapshot& s) {
  std::vector<std::string> extra;
  for (const auto& [k, v] : s.resources) extra.push_back(upperFirst(slice(k, 1)) + std::to_string(v));
  for (const auto& [k, v] : s.stacks) extra.push_back(k + std::to_string(v));
  std::vector<std::string> tags = s.conditions;
  if (s.state && !s.state->empty()) tags.push_back(*s.state);
  std::string out = padStart(std::to_string(s.health), 3) + " " + padStart(std::to_string(s.guard), 3) + " " + padStart(std::to_string(s.exhaustion), 3);
  const std::string ex = join(extra, " ");
  if (!ex.empty()) out += " " + ex;
  if (s.layer) out += " L" + std::to_string(s.layer);
  const std::string tg = join(tags, ",");
  if (!tg.empty()) out += " [" + tg + "]";
  return out;
}

std::string trimStr(const std::string& s) {
  std::size_t b = s.find_first_not_of(' '), e = s.find_last_not_of(' ');
  return b == std::string::npos ? std::string() : s.substr(b, e - b + 1);
}

}  // namespace

std::string formatReport(const Report& r, bool ledger) {
  std::vector<std::string> out;
  std::vector<std::string> ids, groups;
  for (const auto& [id, s] : r.final) {
    if (!s.group) ids.push_back(id);
    else if (std::find(groups.begin(), groups.end(), *s.group) == groups.end()) groups.push_back(*s.group);
  }
  auto members = [&](const std::string& g) {
    std::vector<std::string> m;
    for (const auto& [id, s] : r.final) if (s.group == g) m.push_back(id);
    return m;
  };
  auto gcell = [&](const std::string& g, const OrderedMap<Snapshot>& snap) {
    const auto m = members(g);
    std::size_t out_ = 0;
    for (const auto& id : m) if (snap.find(id)->ko) ++out_;
    return std::to_string(out_) + "/" + std::to_string(m.size()) + " out";
  };
  auto nm = [&](const std::string& id) { return r.final.find(id)->name; };

  out.push_back("FIGHT  " + r.fight);
  out.push_back(std::string("RESULT ") + (r.pass ? "PASS" : "FAIL") + " — " + std::to_string(r.errors.size()) + " error(s), " + std::to_string(r.warnings.size()) + " warning(s)");
  out.push_back("");
  if (!r.errors.empty()) {
    out.push_back("ERRORS");
    for (const auto& e : r.errors) out.push_back("  ✗ " + padEnd(issueCodeName(e.code), 20) + " " + loc(e) + " — " + e.message);
    out.push_back("");
  }
  if (!r.warnings.empty()) {
    out.push_back("WARNINGS");
    for (const auto& w : r.warnings) out.push_back("  ! " + padEnd(issueCodeName(w.code), 20) + " " + loc(w) + " — " + w.message);
    out.push_back("");
  }
  if (ledger) {
    out.push_back("LEDGERS  (per fighter: health guard exhaustion, then resources, layer and [conditions,state])");
    for (std::size_t ri = 0; ri < r.rounds.size(); ++ri) {
      const auto& round = r.rounds[ri];
      out.push_back("");
      const std::size_t nameLen = u16len(round.name);
      out.push_back("── Round " + std::to_string(ri + 1) + " · " + round.name + " " + repeat("─", nameLen < 50 ? 50 - nameLen : 0));
      std::string head = "  " + padEnd("#", 4) + padEnd("actor", 6) + padEnd("input", 12);
      for (const auto& id : ids) head += padEnd(nm(id), 30);
      for (const auto& g : groups) head += padEnd(g, 14);
      out.push_back(head + "result");
      for (const auto& row : round.rows) {
        std::string line = "  " + padEnd(stepText(row.step), 4) + padEnd(slice(row.actor, 5), 6) + padEnd(slice(row.input, 11), 12);
        for (const auto& id : ids) line += padEnd(cell(*row.fighters.find(id)), 30);
        for (const auto& g : groups) line += padEnd(gcell(g, row.fighters), 14);
        out.push_back(line + row.result);
      }
      if (!round.rows.empty()) {
        const auto& last = round.rows.back();
        std::vector<std::string> parts;
        for (const auto& id : ids) parts.push_back(nm(id) + " " + trimStr(cell(*last.fighters.find(id))));
        for (const auto& g : groups) parts.push_back(g + " " + gcell(g, last.fighters));
        out.push_back("  end of round: " + join(parts, " | "));
        out.push_back("  arena: " + (last.arena.empty() ? std::string("—") : last.arena));
      }
      if (round.end && !round.end->empty()) out.push_back("  " + *round.end);
    }
    out.push_back("");
  }
  out.push_back("FINAL");
  for (const auto& id : ids) out.push_back("  " + padEnd(nm(id), 8) + " " + trimStr(cell(*r.final.find(id))));
  for (const auto& g : groups) out.push_back("  " + padEnd(g, 8) + " " + gcell(g, r.final));
  return join(out, "\n");
}

}  // namespace ub
