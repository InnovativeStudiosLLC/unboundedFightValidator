import { test } from "node:test";
import assert from "node:assert/strict";
import { resolve } from "node:path";
import { loadFight } from "../src/load.ts";
import { validateFight } from "../src/engine.ts";
import { formatReport } from "../src/report.ts";

const path = resolve(import.meta.dirname, "../fixtures/fights/zeus-vs-bia.json");
const { fight, rules, kits } = loadFight(path);
const report = validateFight(fight, rules, kits);

test("Zeus vs. Bia: every health, guard, Exhaustion, Momentum and arena claim matches", () => {
  const ledgerish = report.errors.filter(e => e.code !== "ADVANTAGE_MISMATCH");
  assert.deepEqual(ledgerish, []);
});

test("Zeus vs. Bia: the real problems are the four Winded/Spent advantage claims in the Pit", () => {
  assert.equal(report.pass, false);
  assert.deepEqual(report.errors.map(e => [e.code, e.step]), [
    ["ADVANTAGE_MISMATCH", 23],
    ["ADVANTAGE_MISMATCH", 25],
    ["ADVANTAGE_MISMATCH", 30],
    ["ADVANTAGE_MISMATCH", 31],
  ]);
});

test("Zeus vs. Bia: end state matches the handoff", () => {
  assert.deepEqual(
    { h: report.final.zeus.health, g: report.final.zeus.guard, x: report.final.zeus.exhaustion },
    { h: 8, g: 46, x: 0 });
  assert.equal(report.final.bia.health, 14);
  assert.equal(report.final.bia.exhaustion, 95);
  assert.equal(report.final.bia.resources.momentum, 1);
  assert.ok(report.final.bia.conditions.includes("Spent"));
  assert.equal(report.final.bia.layer, 0, "she never reached Layer 1");
  assert.equal(report.arena.sections.A.state, "crater");
  assert.equal(report.arena.walls["A-lip"].state, "marked");
});

test("ledgers print round by round", () => {
  const text = formatReport(report, kits);
  assert.equal(report.rounds.length, 3);
  for (const [i, name] of ["Contact", "The Floor", "The Pit"].entries()) {
    assert.match(text, new RegExp(`Round ${i + 1} · ${name}`));
  }
  assert.equal((text.match(/end of round:/g) ?? []).length, 3);
  assert.equal(report.rounds.flatMap(r => r.rows).length, 37, "one ledger row per step");
  assert.match(text, /R3 The Pit · #23 Bia 1/);
});
