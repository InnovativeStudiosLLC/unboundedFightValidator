// fight-validate: same arguments, output and exit codes as `node src/cli.ts`, plus Phase 2's
// `--clock` (run the beat clock and check claims against the timed ledger) and `--sim` (ignore
// claims, run the clock: the ledger from inputs alone). Built a second time as `fight-sim`, which
// defaults to `--sim`.
// `fight-validate batch …` and `fight-validate archetypes …` run fight-batch and fight-archetypes
// (same arguments) and save the result under reports/batches/.
// Exit code 0 = pass, 1 = illegal steps found, 2 = bad input.

#include <algorithm>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include "commands.hpp"
#include "unbounded/io.hpp"
#include "unbounded/validator.hpp"

namespace {

bool endsWith(const std::string& s, const std::string& suf) { return s.size() >= suf.size() && s.compare(s.size() - suf.size(), suf.size(), suf) == 0; }

// new Date().toLocaleDateString("en-CA"): the local date as YYYY-MM-DD.
std::string today() {
  std::time_t t = std::time(nullptr);
  std::tm tm{};
#if defined(_WIN32)
  localtime_s(&tm, &t);
#else
  localtime_r(&t, &tm);
#endif
  char buf[16];
  std::strftime(buf, sizeof buf, "%Y-%m-%d", &tm);
  return buf;
}

std::string after(const std::vector<std::string>& a, const std::string& flag, const std::string& def = "") {
  auto it = std::find(a.begin(), a.end(), flag);
  return it != a.end() && it + 1 != a.end() ? *(it + 1) : def;
}

// Where a batch is saved: one file per matchup (or archetype run), so a rerun replaces it and git
// shows what moved. Changed values and custom rosters get their own file.
std::filesystem::path batchPath(bool archetypes, const std::vector<std::string>& args) {
  auto has = [&](const char* f) { return std::find(args.begin(), args.end(), f) != args.end(); };
  std::string name;
  if (archetypes) {
    name = "archetypes";
    if (has("--kits") || has("--roster") || has("--archetypes") || has("--opponent")) name += "-custom";
  } else {
    auto it = std::find(args.begin(), args.end(), "--matchup");
    for (auto j = it == args.end() ? it : it + 1; j != args.end() && j->rfind("--", 0) != 0; ++j) {
      if (!name.empty()) name += "-vs-";
      for (const char c : *j) if (c != ':') name += c;
    }
    if (has("--set")) name += "-set";
    if (has("--sweep")) name += "-sweep";
  }
  return std::filesystem::path(after(args, "--root", ".")) / "reports" / "batches" / (name + ".md");
}

// Runs a batch command, prints it as usual and saves the same text as Markdown. --md <path> picks the
// file; --json prints only; --help and bad input save nothing.
int saveBatch(bool archetypes, const std::vector<std::string>& args) {
  std::ostringstream out;
  const int code = archetypes ? fightArchetypes(args, out) : fightBatch(args, out, std::cerr);
  std::cout << out.str();
  auto has = [&](const char* f) { return std::find(args.begin(), args.end(), f) != args.end(); };
  if (code > 1 || has("--json") || has("--help")) return code;
  const std::string md = after(args, "--md");
  const std::filesystem::path p = endsWith(md, ".md") ? std::filesystem::path(md) : batchPath(archetypes, args);
  std::string command = archetypes ? "fight-validate archetypes" : "fight-validate batch";
  for (const auto& a : args) command += " " + a;
  if (p.has_parent_path()) std::filesystem::create_directories(p.parent_path());
  std::ofstream file(p, std::ios::binary);
  file << "# " << p.stem().string() << "\n\nRun " << today() << ": `" << command << "`\n\n```text\n" << out.str() << "```\n";
  if (!file.flush()) {
    std::cerr << "Couldn't write " << p.string() << "\n";
    return 2;
  }
  std::cerr << "Saved: " << p.generic_string() << "\n";
  return code;
}

}  // namespace

int main(int argc, char** argv) {
  const std::vector<std::string> args(argv + 1, argv + argc);
  if (!args.empty() && (args[0] == "batch" || args[0] == "archetypes"))
    return saveBatch(args[0] == "archetypes", {args.begin() + 1, args.end()});
  std::set<std::string> flags;
  for (const auto& a : args) if (a.rfind("--", 0) == 0) flags.insert(a);
  std::optional<std::string> mdOut;
  if (auto it = std::find(args.begin(), args.end(), "--md"); it != args.end() && it + 1 != args.end() && endsWith(*(it + 1), ".md")) mdOut = *(it + 1);
  std::vector<std::string> files;
  for (const auto& a : args) if (a.rfind("--", 0) != 0 && a != mdOut) files.push_back(a);

  if (files.empty() || flags.count("--help")) {
    std::cout << "Usage: fight-validate <fight.json> [--md [out.md]] [--json] [--no-ledger] [--rules <rules.json>] [--clock] [--sim] [--untimed]\n\n"
                 "Validates one choreographed fight against the fighters' kits and the universal rules.\n"
                 "--clock runs the beat clock (rest, guard regen, decay, drains) and checks claims against it.\n"
                 "--sim ignores every claim and runs the clock: the ledger from inputs alone (fight-sim's default).\n"
                 "--untimed turns the clock off for --sim.\n\n"
                 "fight-validate batch --matchup <kit>:<tier> <kit>:<tier> […]   many AI fights (fight-batch's arguments)\n"
                 "fight-validate archetypes […]                                  every kit as every archetype (fight-archetypes')\n"
                 "Both save to reports/batches/ (--md <path.md> to choose the file; --json prints only).\n"
                 "Exit code 0 = pass, 1 = illegal steps found, 2 = bad input.\n";
    return files.empty() ? 2 : 0;
  }

  std::optional<std::string> rulesOverride;
  if (auto it = std::find(args.begin(), args.end(), "--rules"); it != args.end() && it + 1 != args.end()) rulesOverride = *(it + 1);
  std::string fightPath;
  for (const auto& f : files) if (f != rulesOverride) { fightPath = f; break; }

  try {
    const ub::Loaded loaded = ub::loadFight(fightPath, rulesOverride);
#ifdef UB_SIM_DEFAULT
    const bool sim = !flags.count("--validate");
#else
    const bool sim = flags.count("--sim") > 0;
#endif
    ub::RunOptions opts;
    opts.checkClaims = !sim;
    opts.clock = flags.count("--clock") > 0 || (sim && !flags.count("--untimed"));
    const ub::Report report = ub::validateFight(loaded.fight, loaded.rules, loaded.kits, opts);
    if (flags.count("--md")) {
      const std::string md = ub::formatMarkdown(report, loaded.fight, today());
      if (mdOut) {
        const std::filesystem::path p(*mdOut);
        if (p.has_parent_path()) std::filesystem::create_directories(p.parent_path());
        std::ofstream(p, std::ios::binary) << md << "\n";
        std::cout << (report.pass ? "PASS" : "FAIL") << " — " << report.errors.size() << " error(s), " << report.warnings.size() << " warning(s). Report: " << *mdOut << "\n";
      } else std::cout << md << "\n";
    } else if (flags.count("--json")) std::cout << ub::reportJsonText(report) << "\n";
    else std::cout << ub::formatReport(report, !flags.count("--no-ledger")) << "\n";
    return report.pass ? 0 : 1;
  } catch (const std::exception& e) {
    std::cerr << "Couldn't validate " << fightPath << ": " << e.what() << "\n";
    return 2;
  }
}
