import { test } from "node:test";
import assert from "node:assert/strict";
import { codes, run, zeus } from "./helpers.ts";
import type { Kit } from "../src/types.ts";

// ---------- the four classes from the handoff ----------

test("unknown move: Zeus's f+3 is empty until Tier 7", () => {
  const r = run([{ n: 1, actor: "zeus", input: "f+3", outcome: "hit" }]);
  assert.ok(codes(r).includes("UNKNOWN_MOVE"));
  const e = r.errors.find(x => x.code === "UNKNOWN_MOVE")!;
  assert.equal(e.step, 1);
  assert.equal(e.round, 1);
  assert.match(e.message, /no move "f\+3"/);
});

test("unknown move: Bia has nothing on b+1 by design", () => {
  const r = run([{ n: 1, actor: "bia", input: "b+1" }]);
  assert.deepEqual(codes(r), ["UNKNOWN_MOVE"]);
});

test("resource below cost: a move that costs more than the fighter has", () => {
  const kit: Kit = zeus();
  kit.resources = { stormCharge: { min: 0, max: 3, start: 0 } };
  kit.moves.push({ input: "R1+3", name: "Καταιγίδα (test cost)", tier: 1, kind: "state", startup: null, cost: { stormCharge: 3 } });
  const short = run([{ n: 1, actor: "zeus", input: "R1+3" }], { zeusKit: kit, start: { zeus: { resources: { stormCharge: 1 } } } });
  assert.ok(codes(short).includes("RESOURCE_BELOW_COST"));
  assert.match(short.errors.find(e => e.code === "RESOURCE_BELOW_COST")!.message, /costs 3 stormCharge; Zeus has 1/);

  const enough = run([{ n: 1, actor: "zeus", input: "R1+3", claims: { zeus: { stormCharge: 0 } } }],
    { zeusKit: structuredClone(kit), start: { zeus: { resources: { stormCharge: 3 } } } });
  assert.ok(!codes(enough).includes("RESOURCE_BELOW_COST"));
  assert.ok(!codes(enough).includes("LEDGER_MISMATCH"), "cost is deducted");
});

test("requirement unmet: tier — Sky Step at Tier 0", () => {
  const r = run([{ n: 1, actor: "zeus", input: "R1" }], { zeusTier: 0 });
  assert.deepEqual(codes(r), ["REQUIREMENT_UNMET"]);
  assert.match(r.errors[0].message, /unlocks at Tier 1; Zeus is Tier 0/);
});

test("requirement unmet: Rebound without a landed R1→f+2", () => {
  const blocked = run([
    { n: 1, actor: "zeus", input: "R1" },
    { n: 2, actor: "zeus", input: "R1→f+2", outcome: "block" },
    { n: 3, actor: "zeus", input: "Rebound" },
  ]);
  assert.ok(codes(blocked).includes("REQUIREMENT_UNMET"));
  assert.match(blocked.errors.find(e => e.step === 3)!.message, /only after R1→f\+2 hits/);

  const landed = run([
    { n: 1, actor: "zeus", input: "R1" },
    { n: 2, actor: "zeus", input: "R1→f+2", outcome: "hit", env: { section: "A" } },
    { n: 3, actor: "zeus", input: "Rebound" },
    { n: 4, actor: "zeus", input: "R1", note: "Rebound resets the Sky Step limit" },
  ]);
  assert.deepEqual(codes(landed), []);
});

test("requirement unmet: a second Sky Step before touching ground", () => {
  const r = run([
    { n: 1, actor: "zeus", input: "R1" },
    { n: 2, actor: "zeus", input: "R1" },
  ]);
  assert.deepEqual(codes(r), ["REQUIREMENT_UNMET"]);
  assert.match(r.errors[0].message, /one Sky Step per airborne sequence/);
});

test("requirement unmet: air move from the ground", () => {
  const r = run([{ n: 1, actor: "zeus", input: "R1→2", outcome: "hit" }]);
  assert.ok(codes(r).includes("REQUIREMENT_UNMET"));
  assert.match(r.errors[0].message, /must be airborne/);
});

test("requirement unmet: Perfect Guard doesn't work on throws", () => {
  const r = run([{ n: 1, actor: "bia", input: "1+2", outcome: "perfect-guard" }]);
  assert.deepEqual(codes(r), ["REQUIREMENT_UNMET"]);
  assert.match(r.errors[0].message, /throws can't be blocked or Perfect Guarded/);
});

test("requirement unmet: claimed conversion on a non-convertible state (stagger)", () => {
  const r = run([
    { n: 1, actor: "bia", input: "f+3", outcome: "block" },
    { n: 2, actor: "bia", input: "u+1", outcome: "hit", conversion: true },
  ], { start: { zeus: { guard: 10 } } });
  assert.ok(codes(r).includes("REQUIREMENT_UNMET"));
  assert.match(r.errors.find(e => e.step === 2)!.message, /stagger is not convertible/);
});

test("arena contradiction: wall splat into a wall that doesn't exist yet", () => {
  const r = run([{ n: 1, actor: "bia", input: "1+2", outcome: "hit", env: { wall: "A-lip" } }]);
  assert.deepEqual(codes(r), ["ARENA_CONTRADICTION"]);
  assert.match(r.errors[0].message, /Wall "A-lip" doesn't exist/);
});

test("arena contradiction: ground bounce on a section that isn't in the arena", () => {
  const r = run([{ n: 1, actor: "bia", input: "u+2", outcome: "hit", env: { section: "B" } }]);
  assert.deepEqual(codes(r), ["ARENA_CONTRADICTION"]);
});

test("arena contradiction: claimed arena state disagrees with the computed one", () => {
  const r = run([
    { n: 1, actor: "bia", input: "u+2", outcome: "hit", env: { section: "A" }, arena: { A: { state: "crater" } } },
  ]);
  assert.deepEqual(codes(r), ["ARENA_CONTRADICTION"]);
  assert.match(r.errors[0].message, /A\.state: claimed crater, computed intact/);
});

test("arena: a used wall breaks on the second splat, then contradicts on the third", () => {
  const steps = [1, 2, 3].map(n => ({ n, actor: "bia", input: "1+2", outcome: "hit" as const, env: { wall: "W" } }));
  const r = run(steps, { arena: { walls: { W: { state: "intact" } } } });
  assert.equal(r.rounds[0].rows[1].result.includes("wallBreak"), true);
  assert.deepEqual(codes(r), ["ARENA_CONTRADICTION"]);
  assert.equal(r.errors[0].step, 3);
});

// ---------- the extra classes ----------

test("frame mismatch: Spent adds +2f startup", () => {
  const r = run([{ n: 1, actor: "bia", input: "f+1", startup: 12, outcome: "block" }], { start: { bia: { exhaustion: 80 } } });
  assert.deepEqual(codes(r), ["FRAME_MISMATCH"]);
  assert.match(r.errors[0].message, /claimed 12f startup, computed 14f/);
});

test("ledger mismatch: wrong health and Momentum claims", () => {
  const r = run([{ n: 1, actor: "bia", input: "f+1", outcome: "hit", claims: { zeus: { health: 90 }, bia: { momentum: 0 } } }]);
  assert.deepEqual(codes(r), ["LEDGER_MISMATCH", "LEDGER_MISMATCH"]);
});

test("window miss: a guaranteed follow-up that doesn't fit the stagger", () => {
  const r = run([
    { n: 1, actor: "bia", input: "f+3", outcome: "block" },
    { n: 2, actor: "bia", input: "2", outcome: "hit" },
  ], { start: { zeus: { guard: 10 }, bia: { exhaustion: 80 } } });
  assert.ok(codes(r).includes("WINDOW_MISS"), "Spent 2 is 22f, stagger is ~20f");
});

test("interrupt timing is checked", () => {
  const ok = run([
    { n: 1, actor: "bia", input: "1+2" },
    { n: 2, actor: "zeus", input: "1", outcome: "hit", interrupts: true },
  ]);
  assert.deepEqual(codes(ok), []);
  const late = run([
    { n: 1, actor: "bia", input: "1" },
    { n: 2, actor: "zeus", input: "d+2", outcome: "hit", interrupts: true },
  ]);
  assert.deepEqual(codes(late), ["REQUIREMENT_UNMET"]);
});
