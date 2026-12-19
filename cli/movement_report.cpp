// movement-report: prints each kit's derived movement as a Markdown table, for tuning in Notion.
//   movement-report <rules.json> <kit.json>...
#include <fstream>
#include <functional>
#include <iostream>
#include <string>
#include <vector>

#include "unbounded/io.hpp"

namespace {
std::string mmpf(ub::Fixed f) { return ub::formatFixed(f) + " mm/f"; }
std::string burst(const ub::BurstMove& m) { return std::to_string(m.distance) + " mm / " + std::to_string(m.frames) + "f"; }
}  // namespace

int main(int argc, char** argv) {
  if (argc < 3) { std::cerr << "Usage: movement-report <rules.json> <kit.json>...\n"; return 2; }
  try {
    const ub::Rules rules = ub::parseRules(ub::Json::parse(std::ifstream(argv[1])));
    const auto& b = rules.movementBaseline;
    std::vector<std::pair<std::string, ub::MovementProfile>> cols;
    for (int i = 2; i < argc; ++i) {
      const ub::Kit k = ub::parseKit(ub::Json::parse(std::ifstream(argv[i])));
      cols.emplace_back(k.character, ub::deriveMovement(b, k.movement));
    }
    std::vector<std::pair<std::string, std::function<std::string(const ub::MovementProfile&)>>> rows = {
        {"Walk forward / back", [](const ub::MovementProfile& p) { return mmpf(p.walkForward) + " / " + ub::formatFixed(p.walkBack); }},
        {"Run", [](const ub::MovementProfile& p) { return mmpf(p.run); }},
        {"Burst: frames to peak", [](const ub::MovementProfile& p) { return ub::formatFixed(p.burstFrames) + "f"; }},
        {"Acceleration: frames to run speed", [](const ub::MovementProfile& p) { return std::to_string(p.accelerationFrames) + "f (" + ub::formatFixed(p.acceleration) + " mm/f²)"; }},
        {"Sidestep", [](const ub::MovementProfile& p) { return burst(p.sidestep); }},
        {"Sidestep clears a linear attack", [&](const ub::MovementProfile& p) { return p.sidestep.clearFrame ? "frame " + std::to_string(*p.sidestep.clearFrame) : "never (moves " + std::to_string(p.sidestep.distance) + " of " + std::to_string(b.clearance) + " mm)"; }},
        {"Forward dash", [](const ub::MovementProfile& p) { return burst(p.forwardDash); }},
        {"Back dash", [](const ub::MovementProfile& p) { return burst(p.backDash); }},
        {"Back dash out of reach of a jab", [&](const ub::MovementProfile& p) { return "frame " + std::to_string(p.backDash.frameToCover(b.lightExtension)); }},
        {"Air drift", [](const ub::MovementProfile& p) { return p.hasAir ? mmpf(p.airDrift) : std::string("none"); }},
        {"Cross 20 m (dash into run)", [](const ub::MovementProfile& p) { return std::to_string(p.crossFrames) + "f"; }},
        {"Reach: light / heavy / throw", [](const ub::MovementProfile& p) { return std::to_string(p.lightReach) + " / " + std::to_string(p.heavyReach) + " / " + std::to_string(p.throwReach) + " mm"; }},
        {"Pushback", [](const ub::MovementProfile& p) { return std::to_string(p.pushback) + " mm"; }},
    };
    std::cout << "| |";
    for (const auto& c : cols) std::cout << " " << c.first << " |";
    std::cout << "\n| --- |";
    for (std::size_t i = 0; i < cols.size(); ++i) std::cout << " --- |";
    std::cout << "\n";
    for (const auto& [label, fn] : rows) {
      std::cout << "| " << label << " |";
      for (const auto& c : cols) std::cout << " " << fn(c.second) << " |";
      std::cout << "\n";
    }
    return 0;
  } catch (const std::exception& e) {
    std::cerr << "movement-report: " << e.what() << "\n";
    return 2;
  }
}
