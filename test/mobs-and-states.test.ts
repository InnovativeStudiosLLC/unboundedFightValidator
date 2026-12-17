import { test } from "node:test";
import assert from "node:assert/strict";
import { readFileSync } from "node:fs";
import { resolve } from "node:path";
import { validateFight } from "../src/engine.ts";
import { loadFight } from "../src/load.ts";
import type { Fight, FighterEntry, Kit, Step } from "../src/types.ts";
import { rules, zeus } from "./helpers.ts";

const root = resolve(import.meta.dirname, "..");
const kit = (name: string): Kit => JSON.parse(readFileSync(resolve(root, `fixtures/kits/${name}.json`), "utf8"));
const run = (fighters: FighterEntry[], steps: Step[], arena?: Fight["arena"]) => {
  const fight: Fight = {
    schemaVersion: 1, id: "t", title: "t", status: "test", roundMode: "phases", fighters,
    arena: arena ?? { strata: [{ layer: 1, crackLimit: 3 }], sections: {}, walls: {} },
    rounds: [{ name: "Test", steps }],
  };
  const kits = Object.fromEntries(fighters.map(f => [f.id, f.kit as Kit]));
  return validateFight(fight, rules(), kits);
};
const base = { health: 100, guard: 100, exhaustion: 0 };
const zeusAt = (tier: number, res: Record<string, number> = {}): FighterEntry => ({ id: "zeus", kit: zeus(), tier, start: { ...base, resources: res } });
const wraiths = (n = 3): FighterEntry => ({ id: "W", kit: kit("wraith"), tier: 2, count: n, group: "Wraiths", start: base });
const kronus = (res: Record<string, number> = {}): FighterEntry => ({ id: "kronus", kit: kit("kronus"), tier: 10, start: { ...base, resources: res } });

test("mob: wraiths target Zeus by default; Zeus must name a target", () => {
  const r = run([zeusAt(1), wraiths()], [
    { n: 1, actor: "W1", input: "1", outcome: "hit", claims: { zeus: { health: 96 } } },
    { n: 2, actor: "zeus", input: "1", outcome: "hit" },
  ]);
  assert.deepEqual(r.errors.map(e => [e.step, e.code]), [[2, "REQUIREMENT_UNMET"]]);
  assert.match(r.errors[0].message, /needs a "target"/);
});

test("mob: two normals disperse a wraith; hitting it again is flagged once", () => {
  const r = run([zeusAt(1), wraiths()], [
    { n: 1, actor: "zeus", input: "1", target: "W1", outcome: "hit" },
    { n: 2, actor: "zeus", input: "1", target: "W1", outcome: "hit", claims: { W1: { state: "dispersed" } } },
    { n: 3, actor: "zeus", input: "1", target: "W1", outcome: "hit" },
    { n: 4, actor: "zeus", input: "1", target: "W1", outcome: "hit" },
  ]);
  assert.deepEqual(r.errors.map(e => [e.step, e.code]), [[3, "REQUIREMENT_UNMET"]]);
});

test("empty slot: expected-empty input passes, a real move fails", () => {
  assert.deepEqual(run([zeusAt(3), wraiths(1)], [{ n: 1, actor: "zeus", input: "f+3", expect: "empty" }]).errors, []);
  const r = run([zeusAt(3), wraiths(1)], [{ n: 1, actor: "zeus", input: "1", expect: "empty" }]);
  assert.equal(r.errors[0]?.code, "REQUIREMENT_UNMET");
});

test("tier-up: a resource threshold unlocks the next tier mid-fight", () => {
  const z: FighterEntry = { ...zeusAt(3, { airConversions: 99 }), resources: { airConversions: { start: 0, events: { "convert:launch": 1 } } }, tierUp: { resource: "airConversions", at: 100, tier: 4 } };
  const r = run([z, wraiths(1)], [
    { n: 1, actor: "zeus", input: "2", target: "W1", outcome: "hit" },
    { n: 2, actor: "zeus", input: "1", target: "W1", outcome: "hit", conversion: true, claims: { zeus: { tier: 4, airConversions: 100 } } },
  ]);
  assert.deepEqual(r.errors, []);
});

test("Stormform: entry needs 30 Storm Charge; R1→ moves cost 25 and it ends below 25", () => {
  const low = run([zeusAt(4, { stormCharge: 20 }), wraiths(1)], [{ n: 1, actor: "zeus", input: "R1+3" }]);
  assert.match(low.errors[0].message, /needs stormCharge ≥ 30 \(has 20\)/);
  const r = run([zeusAt(4, { stormCharge: 30 }), wraiths(3)], [
    { n: 1, actor: "zeus", input: "R1+3", claims: { zeus: { inState: "stormform" } } },
    { n: 2, actor: "zeus", input: "R1" },
    { n: 3, actor: "zeus", input: "R1→d+2", targets: ["W1", "W2"], extraTargets: 1, outcome: "hit", claims: { zeus: { stormCharge: 5 } } },
  ]);
  assert.deepEqual(r.errors, []);
  assert.deepEqual(r.final.zeus.inStates, [], "Stormform ended");
});

test("area hits need an area-of-effect state", () => {
  const r = run([zeusAt(4), wraiths(2)], [
    { n: 1, actor: "zeus", input: "R1" },
    { n: 2, actor: "zeus", input: "R1→d+2", targets: ["W1", "W2"], outcome: "hit" },
  ]);
  assert.match(r.errors[0].message, /isn't in an area-of-effect state/);
});

test("Χρόνος: grabs stack it on the opponent; each stack adds 1f startup, doubled in Seal", () => {
  const r = run([zeusAt(3), kronus({ gauge: 50 })], [
    { n: 1, actor: "kronus", input: "1+2", outcome: "hit", claims: { zeus: { chronos: 1 } } },
    { n: 2, actor: "zeus", input: "rise, 1", startup: 10, outcome: "block" },
    { n: 3, actor: "kronus", input: "R1", claims: { kronus: { inState: "seal" } } },
    { n: 4, actor: "zeus", input: "1", startup: 10, outcome: "block" },
  ]);
  assert.deepEqual(r.errors.map(e => [e.step, e.code]), [[4, "FRAME_MISMATCH"]]);
  assert.match(r.errors[0].message, /computed 11f \(9 base \+2f 1 Χρόνος\)/);
});

test("Δεσμός chain: follow-ups need the opener and spend gauge; only the opener adds Χρόνος", () => {
  const bad = run([zeusAt(3), kronus({ gauge: 50 })], [{ n: 1, actor: "kronus", input: "3→f+3", outcome: "hit" }]);
  assert.match(bad.errors[0].message, /only after 3 hits/);
  const r = run([zeusAt(3), kronus({ gauge: 0 })], [
    { n: 1, actor: "kronus", input: "3", outcome: "hit", claims: { kronus: { gauge: 25 }, zeus: { chronos: 1 } } },
    { n: 2, actor: "kronus", input: "3→d+3", outcome: "hit", claims: { kronus: { gauge: 3 }, zeus: { chronos: 1 } } },
  ]);
  assert.deepEqual(r.errors, []);
});

test("Καταπίνω needs 50 gauge and consumes all of it", () => {
  const low = run([zeusAt(3), kronus({ gauge: 49 })], [{ n: 1, actor: "kronus", input: "R1+3", outcome: "hit" }]);
  assert.match(low.errors[0].message, /needs gauge ≥ 50/);
  const r = run([zeusAt(3), kronus({ gauge: 60 })], [{ n: 1, actor: "kronus", input: "R1+3", outcome: "hit", claims: { kronus: { gauge: 0 }, zeus: { health: 0 } } }]);
  assert.deepEqual(r.errors, [], "40 + 1.5 × 60 = 130 damage");
});

test("Ἅρπαγος only connects on an airborne target", () => {
  const r = run([zeusAt(3), kronus({ gauge: 30 })], [{ n: 1, actor: "kronus", input: "R1+1+2", outcome: "hit" }]);
  assert.match(r.errors[0].message, /only connects against an airborne target/);
});

test("a crater makes the lips named for that layer", () => {
  const r = run([zeusAt(1), kronus()], [
    { n: 1, actor: "kronus", input: "d+2", outcome: "hit", env: { section: "S" }, arena: { S: { state: "crater", layer: 2 }, "lip 2": { state: "intact" } } },
  ], { strata: [{ layer: 1, crackLimit: 1 }, { layer: 2, crackLimit: 2 }], sections: { S: { layer: 1, cracks: 0, lip: { "2": ["lip 2"] } } }, walls: {} });
  assert.deepEqual(r.errors, []);
});

test("Zeus vs. Wraiths: the real problems are 3 already-dispersed wraiths and a pre-Rebound landing", () => {
  const { fight, rules: rl, kits } = loadFight(resolve(root, "fixtures/fights/zeus-vs-wraiths.json"));
  const r = validateFight(fight, rl, kits);
  assert.deepEqual(r.errors.map(e => [e.round, e.step, e.code]), [
    [1, 8, "REQUIREMENT_UNMET"], [1, 15, "FRAME_MISMATCH"], [1, 29, "REQUIREMENT_UNMET"], [2, 4, "REQUIREMENT_UNMET"],
  ]);
  assert.equal(r.final.zeus.tier, 4);
  assert.equal(r.final.zeus.health, 3);
  assert.equal(r.final.zeus.resources.stormCharge, 20);
});

test("Zeus vs. Kronus (DRAFT): gauge totals, health, Χρόνος count and the pit lip are flagged", () => {
  const { fight, rules: rl, kits } = loadFight(resolve(root, "fixtures/fights/zeus-vs-kronus.json"));
  const r = validateFight(fight, rl, kits);
  const msgs = r.errors.map(e => e.message).join("\n");
  assert.match(msgs, /gauge claimed 87, computed 79/);
  assert.match(msgs, /gauge claimed 176, computed 136/);
  assert.match(msgs, /chronos claimed 5, computed 6/);
  assert.match(msgs, /Wall "pit lip" is already broken/);
  assert.ok(r.warnings.some(w => /gauge claimed 169/.test(w.message) && w.code === "UNTIMED"), "the in-Seal gauge claim is a warning");
  assert.ok(!r.errors.some(e => e.code === "FRAME_MISMATCH"), "jab startups (10f with one Χρόνος stack) all match");
});
