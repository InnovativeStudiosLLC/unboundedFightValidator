#pragma once
// Test helpers, ported from legacy-ts/test/helpers.ts. Fights are written as JSON (raw string literals),
// the same shape the TS tests build as object literals, and go through the real loader.

#include <catch2/catch.hpp>

#include <optional>
#include <string>
#include <vector>

#include "unbounded/io.hpp"
#include "unbounded/validator.hpp"

namespace ub::test {

Json fixture(const std::string& relPath);  // relative to the repo root
inline Json rules() { return fixture("fixtures/rules/universal.json"); }
inline Json zeus() { return fixture("fixtures/kits/zeus.json"); }
inline Json bia() { return fixture("fixtures/kits/bia.json"); }
inline Json kit(const std::string& name) { return fixture("fixtures/kits/" + name + ".json"); }
inline Json j(const char* text) { return Json::parse(text); }

struct MiniOpts {
  Int zeusTier = 1;
  Int biaTier = 2;
  std::optional<Json> zeusKit, biaKit;
  std::optional<Int> distance;      // 1-D distance on, fighters this far apart (mm)
  Json startZeus = Json::object();  // merged over { health: 100, guard: 100, exhaustion: 0 }
  Json startBia = Json::object();
  Json arena = Json::object();      // merged over the default arena (top-level keys)
  RunOptions options;               // Phase 2: claims on/off, clock on/off
};

// A Zeus vs. Bia fight built from the real kits, with only the steps a test needs.
Report run(const Json& steps, const MiniOpts& o = {});

// Any fighters, one round of steps (mobs-and-states.test.ts).
Report runWith(const Json& fighters, const Json& steps, const std::optional<Json>& arena = std::nullopt);

// A fixture fight, loaded the way the CLI loads it.
Report runFixture(const std::string& name, const RunOptions& opts = {});

// The fixture with every claim removed: step claims, at, adv, startup, arena claims, round-start
// claims and final. What's left are the inputs.
Loaded inputsOnly(const std::string& name);

std::vector<std::string> codes(const Report& r);
std::vector<std::string> codesAt(const Report& r);  // "step:CODE"
const Issue* firstAt(const Report& r, const std::string& step);
bool contains(const std::string& haystack, const std::string& needle);

}  // namespace ub::test
