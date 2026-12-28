// fight-mes: scores kits with MES (Move Effectiveness Score), from the Move List Creation Guide.
//   fight-mes [zeus:1 bia:2 …] [--roster fixtures/roster.json] [--json] [--root <repo>]
// No kits: the roster. Prints Markdown for each character's MES Evaluation page.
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
    bool json = false;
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
    if (kits.empty()) {
      const ub::Json r = readJson(root / roster);
      for (const auto& k : r.at("kits")) kits.emplace_back(k.at("kit").get<std::string>(), k.at("tier").get<ub::Int>());
    }

    const ub::Rules rules = ub::parseRules(readJson(root / "fixtures" / "rules" / "universal.json"));
    const ub::MesRules mes = ub::loadMesRules(root);
    if (kits.empty()) throw std::runtime_error("The roster lists no kits.");
    std::vector<ub::MesReport> reports;
    double averages = 0;
    for (const auto& [kit, tier] : kits) {
      reports.push_back(ub::scoreKit(ub::parseKit(readJson(root / "fixtures" / "kits" / (kit + ".json"))), tier, rules, mes));
      averages += reports.back().average;
    }
    if (json) {
      ub::Json o = ub::Json::array();
      for (const auto& r : reports) o.push_back(ub::mesToJson(r));
      std::cout << o.dump(2) << "\n";
      return 0;
    }
    std::optional<double> mean;
    if (reports.size() > 1) mean = averages / static_cast<double>(reports.size());
    for (std::size_t i = 0; i < reports.size(); ++i) std::cout << (i ? "\n" : "") << ub::formatMes(reports[i], mean);
    std::cout << "\nMES is a raw total, not the 1–10 scale on the old Notion pages. It doesn't score frame advantage.\n"
                 "Provisional values: fixtures/rules/mes.json.\n";
    return 0;
  } catch (const std::exception& e) {
    std::cerr << "fight-mes: " << e.what() << "\n";
    return 2;
  }
}
