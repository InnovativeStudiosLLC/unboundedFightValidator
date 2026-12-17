#!/usr/bin/env node
import { loadFight } from "./load.ts";
import { validateFight } from "./engine.ts";
import { writeFileSync, mkdirSync } from "node:fs";
import { dirname } from "node:path";
import { formatReport } from "./report.ts";
import { formatMarkdown } from "./markdown.ts";

const args = process.argv.slice(2);
const flags = new Set(args.filter(a => a.startsWith("--")));
const mdIdx = args.indexOf("--md");
const mdOut = mdIdx >= 0 && args[mdIdx + 1]?.endsWith(".md") ? args[mdIdx + 1] : undefined;
const files = args.filter(a => !a.startsWith("--") && a !== mdOut);

if (files.length === 0 || flags.has("--help")) {
  console.log(`Usage: node src/cli.ts <fight.json> [--md [out.md]] [--json] [--no-ledger] [--rules <rules.json>]

Validates one choreographed fight against the fighters' kits and the universal rules.
Exit code 0 = pass, 1 = illegal steps found, 2 = bad input.`);
  process.exit(files.length === 0 ? 2 : 0);
}

const rulesIdx = args.indexOf("--rules");
const rulesOverride = rulesIdx >= 0 ? args[rulesIdx + 1] : undefined;
const fightPath = files.find(f => f !== rulesOverride)!;

try {
  const { fight, rules, kits } = loadFight(fightPath, rulesOverride);
  const report = validateFight(fight, rules, kits);
  if (flags.has("--md")) {
    const md = formatMarkdown(report, kits, fight);
    if (mdOut) {
      mkdirSync(dirname(mdOut), { recursive: true });
      writeFileSync(mdOut, md + "\n");
      console.log(`${report.pass ? "PASS" : "FAIL"} — ${report.errors.length} error(s), ${report.warnings.length} warning(s). Report: ${mdOut}`);
    } else console.log(md);
  } else if (flags.has("--json")) console.log(JSON.stringify(report, null, 2));
  else console.log(formatReport(report, kits, { ledger: !flags.has("--no-ledger") }));
  process.exit(report.pass ? 0 : 1);
} catch (e) {
  console.error(`Couldn't validate ${fightPath}: ${(e as Error).message}`);
  process.exit(2);
}
