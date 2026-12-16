# RETURN — Unbounded fight validator V1

Built 2026-12-16. TypeScript on Node 22 (`node --test`, no build step). It was built in the connector session, so the fixtures are **real Notion data**, not a DRAFT schema:

- Zeus kit ← `Zeus / 🎮 Move Grid` (edited 2026-12-15)
- Bia kit ← `Bia / Move Grid` (edited 2026-12-15)
- Universal rules ← `💥 Combat State System` (edited 2026-12-15)
- Fight ← Fight Ledger No. 6 `Zeus vs. Bia`, beat tables approved 2026-12-15

## Acceptance criteria

- [x] Kit and fight schema documented in `SCHEMA.md`
- [x] Catches each error class, with at least one test each: unknown move, resource below cost, requirement unmet (tier, `requires`, Sky Step limit, throw guarded, bad conversion), arena contradiction (missing wall, missing section, wrong arena claim, spent wall). Also tested: frame, ledger, window and interrupt checks. 21 tests, all passing
- [x] The real fight validates, and its real problems are reported (below)
- [x] Ledgers print round by round, one row per beat, with an end-of-round line and the arena state

## What Zeus vs. Bia showed

**Every number in the ledger reconciles.** That covers all 37 beats: health, guard, Exhaustion, Momentum, Winded/Spent, the guard break and refill to 50, the crumple conversion (12 × 2.25 = 27), Section A cracking 2→3 into a crater, the layer-2 pit floor, the wall splat into the lip, and the end state (Zeus 8/46/0, Bia 14, Spent at 95, M1, never Layer 1). All the startup values in the Frames column, including the Spent +2f ones, match too. The interrupt at #26 is legal: a 9f jab against her 12f throw at a disadvantage.

**4 errors, all of one kind.** Each one is a frame-advantage claim made while Bia was Winded or Spent:

| Beat | Claim | Computed | Why |
| --- | --- | --- | --- |
| #23 Bia 1 (blocked) | B −2 | −4 | Winded: +2f recovery |
| #25 Bia 1+2 | at −4 | −6 | Follows from #24: R1 PG'd (−4) while Winded |
| #30 Bia u+1 (hit) | +3 | +1 | Spent: +2f recovery |
| #31 Bia 1 (blocked) | B −2 | −4 | Spent: +2f recovery |

The Combat State System says Winded is "+2f recovery on everything, so whiffs get easier to punish". Extra recovery also worsens advantage on block and on hit. The choreography applied Spent's +2f **startup** but never the recovery. **None of this changes what happens:** #26's interrupt still works at −6 (9f against 18f). **Your call:** if recovery is meant to affect only whiff punishes, set `recoveryPenaltyAffectsAdvantage: false` in the rules and the fight passes clean.

**Warnings worth knowing:** Momentum decay and Exhaustion rest can't be checked, because the beats have no frame timing. Guard regen is undefined (the fight assumes none). Rebound has no frame values. An interrupted attack's Exhaustion cost is undefined. The wall-splat range gate after a carrying throw is undefined. That last one is the open item from the handoff, and it's the beat the near-kill depends on.

## How Notion maps to the schema

| Notion | Schema |
| --- | --- |
| Move Grid → tier sections (Tier 0 Base Grid, Tier 1 R1, Tier 2…) | `moves[].tier` |
| Input / Startup / Block / Hit columns | `input`, `startup`, `onBlock`, and `onHit` or `hitState` (Launch → `launch`, KD → `hardKD`, Crumple, Ground bounce…) |
| Dmg / Guard columns (Bia only) | `damage`, `guardDamage` |
| Landing column (Zeus Tier 1) | `landing` |
| Notes: "Armour frames 5–14", "Evasive f8–14", "carries 1 width", "Wall splat if carried into a wall" | `armour`, `evasive`, `carry`, `wall` |
| Prose rules: "One Sky Step per airborne sequence", Rebound, Respawn "an input, not automatic" | `effects`, `hitEffects`, `requires` |
| Bia's Momentum rules table and Layers table | `resources.momentum.events/decay`, `layers[]` |
| Combat State System: Vulnerable States, Terminal States, Perfect Guard, Exhaustion | `rules.states`, `rules.terminal`, `rules.perfectGuard`, `rules.exhaustion` |
| Fight Ledger row: Tiers, Tier Check | `fighters[].tier` |
| Provisional Numbers → "Entering" | `fighters[].start` |
| Arena and Structure | `arena` (sections, strata crack limits, walls) |
| Each `#` table under a heading (Contact / The Floor / The Pit) | one `rounds[]` entry, `roundMode: "phases"` |
| Bold state line under a heading ("Zeus 36, guard 23, Exh 0…") | `rounds[].claims` |
| Table row: # / Actor / Input / Frames | `n`, `actor`, `input`, `startup` |
| Result column: "Blocked", "Whiff", "Perfect Guard", "Hit", "At +8", "B −3", "Crumple", "WALL SPLAT" | `outcome`, `at`, `adv`, `env`, and `state` claims |
| Resource column: "Z guard 89. B Exh 4. M1" | `claims` |
| End paragraph | `final` |

## Gaps where the Notion data is ambiguous

1. **Zeus's grid has no Dmg or Guard columns.** Bia's has both. Zeus's damage for 1, 2, u+2 and R1→f+2 only exists in the No. 6 fight's Provisional Numbers. If another fight uses a different number, the two will silently disagree. Suggest adding Dmg/Guard columns to Zeus's grid (and to every grid made before Dec 10).
2. **Zeus 1+2 has no hit state.** The grid says only "22 dmg", and the fight calls it a Soft KD.
3. **Where an outcome is written varies.** Usually it's in the attacker's row ("Blocked"). Sometimes it's in the defender's next row (#16→#17 Sky Step whiff, #36→#37 Perfect Guard), and that row's resource cell carries the attacker's Exhaustion. The schema handles both (`outcome` vs. `resolves`), but an exporter has to tell them apart. One column convention would make this mechanical.
4. **The Input column is free text:** "walk in", "dash, f+3", "rise, dash", "—", "Rebound", "guard", "recover". I mapped these to a fixed token list (`rules.movement`). Anything new needs adding there.
5. **"Rounds" are narrative phases**, not game rounds. Momentum carries across them and even across fights (Bia enters at M1 from the Zelus fight). Nothing records which applies, so the schema has `roundMode`.
6. **No frame timing between beats**, so Momentum decay (120f), Exhaustion rest (60f) and guard regen can't be checked. A rough "frames elapsed" column, or a rule that each beat costs its startup plus recovery, would unlock this.
7. **Winded/Spent recovery vs. advantage.** See the errors above.
8. **Floor rules disagree.** Zeus's grid still says R1→f+2 "floor breaks on already-spent floor". The Combat State System says that's superseded by cracks and craters. The validator follows cracks, and the Zeus grid line is stale.
9. **Crack limits per layer** (3 for Section A, 2 for the pit floor) come from the fight page, not a shared arena spec. The pit lip's name ("A-lip") is mine.
10. **Undefined rules.** Guard regen rate, Rebound frames, wall-splat range after a carry, the Exhaustion cost of an interrupted attack, damage through armour, what a respawn restores besides health, and whether a Sky Step costs dash Exhaustion (the validator treats it as free, which matches the fight).
11. **Conditions vs. stages.** Only Spent counts as a condition, but the fight writes "Winded" the same way. The validator records both as tags. Condition-counting mechanics like Penia's Want will need to tell them apart.
12. **Two-fighter assumption.** Team fights need a `target` on each attacking step. The schema has it, but nothing in Notion records it.

## Not done (next, here)

- **Notion exporter.** Read a character's Move Grid page and a Fight Ledger row into these JSON files. The table shapes are regular, but the gaps above (especially 3, 4 and 1) need a convention first.
- **Choreography skill hook.** Have `unbounded-fight-choreography` emit the fight JSON alongside its beat tables and run the validator before writing Validation Findings.
- Not checked yet: landing recovery, whiff punish windows (`whiffRecovery`), the armour-frame timing of trades, the Perfect Guard 4f window itself (needs timing), and Layer armour removal in practice (Bia never reached Layer 1).
