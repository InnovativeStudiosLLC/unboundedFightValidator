#include "helpers.hpp"

#include <fstream>
#include <sstream>

namespace ub::test {

Json fixture(const std::string& relPath) {
  std::ifstream in(std::string(UNBOUNDED_ROOT) + "/" + relPath, std::ios::binary);
  REQUIRE(in.good());
  std::stringstream ss;
  ss << in.rdbuf();
  return Json::parse(ss.str());
}

static Report validate(const Json& fight, const RunOptions& opts = {}) {
  const Loaded l = resolveFight(fight, UNBOUNDED_ROOT);
  return validateFight(l.fight, l.rules, l.kits, opts);
}

Report run(const Json& steps, const MiniOpts& o) {
  Json startZ = j(R"({ "health": 100, "guard": 100, "exhaustion": 0 })");
  startZ.update(o.startZeus);
  Json startB = j(R"({ "health": 100, "guard": 100, "exhaustion": 0 })");
  startB.update(o.startBia);
  Json arena = j(R"({ "strata": [{ "layer": 1, "crackLimit": 3 }, { "layer": 2, "crackLimit": 2 }], "sections": { "A": { "layer": 1, "cracks": 0 } }, "walls": {} })");
  arena.update(o.arena);
  Json fight = Json::object();
  fight["schemaVersion"] = 1;
  fight["id"] = "test";
  fight["title"] = "test";
  fight["status"] = "test";
  fight["roundMode"] = "phases";
  fight["rules"] = rules();
  fight["fighters"] = Json::array({
      Json{{"id", "zeus"}, {"kit", o.zeusKit.value_or(zeus())}, {"tier", o.zeusTier}, {"start", startZ}},
      Json{{"id", "bia"}, {"kit", o.biaKit.value_or(bia())}, {"tier", o.biaTier}, {"start", startB}},
  });
  if (o.distance) fight["distance"] = *o.distance;
  fight["arena"] = arena;
  fight["rounds"] = Json::array({Json{{"name", "Test"}, {"steps", steps}}});
  return validate(fight, o.options);
}

Report runWith(const Json& fighters, const Json& steps, const std::optional<Json>& arena) {
  Json fight = Json::object();
  fight["schemaVersion"] = 1;
  fight["id"] = "t";
  fight["title"] = "t";
  fight["status"] = "test";
  fight["roundMode"] = "phases";
  fight["rules"] = rules();
  fight["fighters"] = fighters;
  fight["arena"] = arena.value_or(j(R"({ "strata": [{ "layer": 1, "crackLimit": 3 }], "sections": {}, "walls": {} })"));
  fight["rounds"] = Json::array({Json{{"name", "Test"}, {"steps", steps}}});
  return validate(fight);
}

Report runFixture(const std::string& name, const RunOptions& opts) {
  const Loaded l = loadFight(std::string(UNBOUNDED_ROOT) + "/fixtures/fights/" + name + ".json");
  return validateFight(l.fight, l.rules, l.kits, opts);
}

Loaded inputsOnly(const std::string& name) {
  Loaded l = loadFight(std::string(UNBOUNDED_ROOT) + "/fixtures/fights/" + name + ".json");
  for (Round& r : l.fight.rounds) {
    r.claims.reset();
    r.arena.reset();
    for (Step& s : r.steps) { s.claims.reset(); s.arena.reset(); s.adv = {}; s.at.reset(); s.startup.reset(); }
  }
  l.fight.final.reset();
  return l;
}

std::vector<std::string> codes(const Report& r) {
  std::vector<std::string> out;
  for (const auto& e : r.errors) out.emplace_back(issueCodeName(e.code));
  return out;
}

std::vector<std::string> codesAt(const Report& r) {
  std::vector<std::string> out;
  for (const auto& e : r.errors) out.push_back((e.step ? stepText(*e.step) : "-") + ":" + issueCodeName(e.code));
  return out;
}

const Issue* firstAt(const Report& r, const std::string& step) {
  for (const auto& e : r.errors) if (e.step && stepText(*e.step) == step) return &e;
  return nullptr;
}

bool contains(const std::string& haystack, const std::string& needle) { return haystack.find(needle) != std::string::npos; }

}  // namespace ub::test
