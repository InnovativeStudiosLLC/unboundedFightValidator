// Parries (Jacob, 2026-12-21): what a parry catches, when, and from how far.
#include "helpers.hpp"

#include "unbounded/batch.hpp"

using namespace ub;
using namespace ub::test;

namespace {

using V = std::vector<std::string>;

// Errors only (the shared codes() helper may include warnings).
V errorCodes(const Report& r) {
  V c;
  for (const auto& e : r.errors) c.push_back(issueCodeName(e.code));
  return c;
}
std::string messages(const Report& r) {
  std::string s;
  for (const auto& e : r.errors) s += e.message + "\n";
  for (const auto& e : r.warnings) s += e.message + "\n";
  return s;
}
Json& move(Json& kit, const std::string& input) {
  for (auto& m : kit["moves"]) if (m["input"] == input) return m;
  throw std::runtime_error("no move " + input);
}
// Bia jabs (1, 9f) or swings (2, 20f); Zeus parries with b+1 (7f).
Report parry(const char* biaInput, const MiniOpts& o = {}) {
  Json steps = Json::array();
  steps.push_back(Json{{"n", 1}, {"actor", "bia"}, {"input", biaInput}});
  steps.push_back(Json{{"n", 2}, {"actor", "zeus"}, {"input", "b+1"}, {"outcome", "hit"}, {"interrupts", true}});
  return run(steps, o);
}
template <class F>
bool throwsWith(F f, const std::string& part) {
  try {
    f();
  } catch (const std::exception& e) {
    return std::string(e.what()).find(part) != std::string::npos;
  }
  return false;
}
bool has(const std::string& text, const std::string& part) { return text.find(part) != std::string::npos; }

}  // namespace

TEST_CASE("parry: a written parry is timed, so a slow strike far outside the catch window is still caught") {
  CHECK(errorCodes(parry("1")).empty());  // lands on 9, the window opens on 7
  CHECK(errorCodes(parry("2")).empty());  // lands on 20: the parrier times it
}

TEST_CASE("parry: it can't be up before a strike that lands first") {
  MiniOpts o;
  o.zeusKit = zeus();
  move(*o.zeusKit, "b+1")["startup"] = 10;
  const Report r = parry("1", o);
  CHECK(errorCodes(r) == V{"REQUIREMENT_UNMET"});
  CHECK(has(messages(r), "it lands first, on frame 9"));
}

TEST_CASE("parry: catches strikes only") {
  const Report r = parry("1+2");  // Bia's throw
  CHECK(has(messages(r), "a parry catches strikes only"));
}

TEST_CASE("parry: a strike that falls short leaves nothing to catch") {
  MiniOpts o;
  o.distance = 1300;  // Bia's jab reaches 1160 mm
  const Report r = parry("1", o);
  CHECK(has(messages(r), "it falls short"));
}

TEST_CASE("parry: by default it catches any strike that reaches; catchRange makes it short") {
  MiniOpts o;
  o.distance = 1000;
  CHECK(errorCodes(parry("1", o)).empty());
  o.zeusKit = zeus();
  move(*o.zeusKit, "b+1")["catchRange"] = 900;
  const Report r = parry("1", o);
  CHECK(errorCodes(r) == V{"REQUIREMENT_UNMET"});
  CHECK(has(messages(r), "beyond the parry's 900 mm catch range"));
  move(*o.zeusKit, "b+1")["catchRange"] = 1000;
  CHECK(errorCodes(parry("1", o)).empty());
}

TEST_CASE("parry: catches filters by limb and height; an untagged strike is caught with a warning") {
  MiniOpts o;
  o.zeusKit = zeus();
  move(*o.zeusKit, "b+1")["catches"] = j(R"({ "limb": ["kick"] })");
  o.biaKit = bia();
  move(*o.biaKit, "1")["limb"] = "punch";
  Report r = parry("1", o);
  CHECK(errorCodes(r) == V{"REQUIREMENT_UNMET"});
  CHECK(has(messages(r), "it's a punch and the parry only catches kick"));
  move(*o.biaKit, "1")["limb"] = "kick";
  CHECK(errorCodes(parry("1", o)).empty());

  move(*o.zeusKit, "b+1")["catches"] = j(R"({ "height": ["high", "mid"] })");
  move(*o.biaKit, "1")["height"] = "low";
  r = parry("1", o);
  CHECK(has(messages(r), "it hits low and the parry only catches high, mid"));

  move(*o.biaKit, "1").erase("height");
  r = parry("1", o);
  CHECK(errorCodes(r).empty());
  CHECK(has(messages(r), "has no height tag"));
}

TEST_CASE("parry: the kit fields are checked when loading") {
  Json k = zeus();
  move(k, "1")["catchWindow"] = 3;
  MiniOpts o;
  o.zeusKit = k;
  CHECK(throwsWith([&] { parry("1", o); }, "are for parries"));
  k = zeus();
  move(k, "1")["height"] = "overhead";
  o.zeusKit = k;
  CHECK(throwsWith([&] { parry("1", o); }, "high, mid or low"));
}

TEST_CASE("parry (AI): blind parries miss strikes past the window; slow ones can be reacted to; all legal") {
  // Zeus mirror where both parry a lot. A 1f window misses more than a 30f one; reactions catch slow strikes.
  const auto runWindow = [](Int window) {
    Json zk = zeus();
    Int idx = 0;
    for (std::size_t i = 0; i < zk["moves"].size(); ++i) if (zk["moves"][i]["input"] == "b+1") idx = static_cast<Int>(i);
    std::vector<Override> o{parseOverride("zeus.profile.neutral.parry=40"), parseOverride("zeus2.profile.neutral.parry=40"),
                            parseOverride("zeus.profile.moves.f+2=60"), parseOverride("zeus2.profile.moves.f+2=60"),  // 20f: slow enough to react to
                            parseOverride("zeus.kit.moves." + std::to_string(idx) + ".catchWindow=" + std::to_string(window)),
                            parseOverride("zeus2.kit.moves." + std::to_string(idx) + ".catchWindow=" + std::to_string(window))};
    const Matchup m = loadMatchup(UNBOUNDED_ROOT, {"zeus:1", "zeus:1"}, o);
    BatchOptions bo;
    bo.count = 40;
    return runBatch(m.loaded.fight, m.loaded.rules, m.loaded.kits, m.profiles, bo);
  };
  const BatchResult narrow = runWindow(1), wide = runWindow(30);
  CHECK(narrow.illegalFights == 0);
  CHECK(wide.illegalFights == 0);
  const auto count = [](const BatchResult& r, const std::string& key) {
    for (const auto& [k, n] : r.provisional) if (k.find(key) != std::string::npos) return n;
    return Int{0};
  };
  CHECK(count(narrow, "after the parry's catch window") > count(wide, "after the parry's catch window"));
  CHECK(count(wide, "after the parry's catch window") == 0);
  CHECK(count(narrow, "timed and caught") > 0);
}
