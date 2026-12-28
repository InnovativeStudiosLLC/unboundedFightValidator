// fight-mes: scores kits with MES (Move Effectiveness Score), from the Move List Creation Guide.
//   fight-mes [zeus:1 bia:2 …] [--roster fixtures/roster.json] [--json] [--root <repo>]
// No kits: the roster. Prints Markdown for each character's MES Evaluation page, and judges each kit
// against the other roster kits at the same tier, with an allowance for complex kits.
// Exit code 0 = done, 2 = bad input.
#include <algorithm>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

#include "unbounded/mes.hpp"

namespace {
ub::Json readJson(const std::filesystem::path& p) {
  std::ifstream in(p, std::ios::binary);
  if (!in) throw std::runtime_error("Can't read " + p.string());
  return ub::Json::parse(in);
}
}  // namespace

int main(int argc, char** argv) {
  try {
    std::filesystem::path root = ".", roster = "fixtures/roster.json";
    bool json = false, useRoster = false;
    std::vector<std::pair<std::string, ub::Int>> kits;
    for (int i = 1; i < argc; ++i) {
      const std::string a = argv[i];
      if (a == "--help") {
        std::cout << "Usage: fight-mes [<kit>:<tier> …] [--roster fixtures/roster.json] [--json] [--root <repo>]\n";
        return 0;
      }
      if (a == "--json") { json = true; continue; }
      if (a == "--root" || a == "--roster") {
        if (i + 1 >= argc) throw std::runtime_error(a + " needs a path.");
        (a == "--root" ? root : roster) = argv[++i];
        continue;
      }
      const auto c = a.find(':');
      if (c == std::string::npos || a.rfind("--", 0) == 0) throw std::runtime_error("Kits look like zeus:1, got \"" + a + "\".");
      std::size_t used = 0;
      const std::string t = a.substr(c + 1);
      ub::Int tier = -1;
      try { tier = std::stoll(t, &used); } catch (const std::exception&) { used = 0; }
      if (used == 0 || used != t.size() || tier < 0) throw std::runtime_error("Kits look like zeus:1, got \"" + a + "\".");
      kits.emplace_back(a.substr(0, c), tier);
    }
    useRoster = kits.empty();
    const ub::Json rosterFile = readJson(root / roster);
    std::vector<std::string> names;
    ub::Int built = 0;
    for (const auto& k : rosterFile.at("kits")) {
      names.push_back(k.at("kit").get<std::string>());
      built = std::max(built, k.at("tier").get<ub::Int>());
      if (useRoster) kits.emplace_back(names.back(), k.at("tier").get<ub::Int>());
    }
    if (kits.empty()) throw std::runtime_error("The roster lists no kits.");

    const ub::Rules rules = ub::parseRules(readJson(root / "fixtures" / "rules" / "universal.json"));
    const ub::MesRules mes = ub::loadMesRules(root);
    auto score = [&](const std::string& kit, ub::Int tier) {
      return ub::scoreKit(ub::parseKit(readJson(root / "fixtures" / "kits" / (kit + ".json"))), tier, rules, mes);
    };
    ub::Json out = ub::Json::array();
    bool pastBuilt = false;
    for (std::size_t i = 0; i < kits.size(); ++i) {
      const auto& [kit, tier] = kits[i];
      const ub::MesReport r = score(kit, tier);
      // Same-tier parity: judged against the other roster kits at this kit's tier.
      double sum = 0;
      int n = 0;
      for (const auto& other : names) if (other != kit) { sum += score(other, tier).average; ++n; }
      std::optional<ub::MesVerdict> v;
      if (n > 0) v = ub::judge(r, sum / n, mes);
      if (json) out.push_back(ub::mesToJson(r, v));
      else std::cout << (i ? "\n" : "") << ub::formatMes(r, v);
      pastBuilt = pastBuilt || tier > built;
    }
    if (json) {
      std::cout << out.dump(2) << "\n";
      return 0;
    }
    if (pastBuilt) std::cout << "\nThe roster is only built to Tier " << built << ", so bands above that compare against unfinished kits.\n";
    std::cout << "\nMES doesn't score movement or R1. Weights and provisional values: fixtures/rules/mes.json.\n";
    return 0;
  } catch (const std::exception& e) {
    std::cerr << "fight-mes: " << e.what() << "\n";
    return 2;
  }
}
