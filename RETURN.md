# RETURN — Unbounded fight validator V1

Built 2026-12-16. TypeScript on Node 22 (`node --test`, no build step). It was built in the connector session, so the fixtures are **real Notion data**, not a DRAFT schema:

- Zeus kit ← `Zeus / 🎮 Move Grid` (edited 2026-12-15)
- Bia kit ← `Bia / Move Grid` (edited 2026-12-15)
- Universal rules ← `💥 Combat State System` (edited 2026-12-15)
- Fight ← Fight Ledger No. 6 `Zeus vs. Bia`, beat tables approved 2026-12-15
- Added 2026-12-16: Kronus kit ← `Kronus / 🎮 Move Grid` + `🪜 Tiered Evolution Table`; Wraith kit ← the draft grid on the Wraiths ledger row; Zeus Tier 4 Storm Charge ← the Wraiths fight's provisional numbers
- Fight ← Fight Ledger No. 2 `Zeus vs. Wraiths (Underworld)`, beat tables approved 2026-10-12
- Fight ← `⚔️ Fight Choreography — Zeus vs. Kronus (Prequel Act 1)`, **prose only**, so the fixture is a DRAFT with inferred inputs marked

## Acceptance criteria

- [x] Kit and fight schema documented in `SCHEMA.md`
- [x] Catches each error class, with at least one test each: unknown move, resource below cost, requirement unmet (tier, `requires`, Sky Step limit, throw guarded, bad conversion), arena contradiction (missing wall, missing section, wrong arena claim, spent wall). Also tested: frame, ledger, window and interrupt checks, mobs, Stormform, Χρόνος, the Δεσμός chain, Καταπίνω, Ἅρπαγος, tier-up, empty slots, crater lips. 34 tests, all passing
- [x] The real fight validates, and its real problems are reported (below)
- [x] Ledgers print round by round, one row per beat, with an end-of-round line and the arena state

## What Zeus vs. Bia showed

**Every number in the ledger reconciles.** That covers all 37 beats: health, guard, Exhaustion, Momentum, Winded/Spent, the guard break and refill to 50, the crumple conversion (12 × 2.25 = 27), Section A cracking 2→3 into a crater, the layer-2 pit floor, the wall splat into the lip, and the end state (Zeus 8/46/0, Bia 14, Spent at 95, M1, never Layer 1). All the startup values in the Frames column, including the Spent +2f ones, match too. The interrupt at #26 is legal: a 9f jab against her 12f throw at a disadvantage.

**Resolved 2026-12-19: the fight passes.** Jacob decided that +2f recovery means everything: block, hit and whiff advantage. The four claims below were corrected in Notion and in the fixture (`recoveryPenaltyAffectsAdvantage: true`).

**Was: 4 errors, all of one kind.** Each one was a frame-advantage claim made while Bia was Winded or Spent:

| Beat | Claim | Computed | Why |
| --- | --- | --- | --- |
| #23 Bia 1 (blocked) | B −2 | −4 | Winded: +2f recovery |
| #25 Bia 1+2 | at −4 | −6 | Follows from #24: R1 PG'd (−4) while Winded |
| #30 Bia u+1 (hit) | +3 | +1 | Spent: +2f recovery |
| #31 Bia 1 (blocked) | B −2 | −4 | Spent: +2f recovery |

The Combat State System says Winded is "+2f recovery on everything, so whiffs get easier to punish". Extra recovery also worsens advantage on block and on hit. The choreography applied Spent's +2f **startup** but never the recovery. **None of this changes what happens:** #26's interrupt still works at −6 (9f against 18f). **Your call:** if recovery is meant to affect only whiff punishes, set `recoveryPenaltyAffectsAdvantage: false` in the rules and the fight passes clean.

**Warnings worth knowing:** Momentum decay and Exhaustion rest can't be checked, because the beats have no frame timing. Guard regen is undefined (the fight assumes none). Rebound has no frame values. An interrupted attack's Exhaustion cost is undefined. The wall-splat range gate after a carrying throw is undefined. That last one is the open item from the handoff, and it's the beat the near-kill depends on.

## What Zeus vs. Wraiths showed

**4 errors. Every health, Storm Charge, unlock-counter, tier and arena claim reconciles,** including the Tier 4 unlock at exactly 100 air conversions, the two Stormform activations, both pits and lips A–C.

| Beat | Problem |
| --- | --- |
| R1 #8, R1 #29, R2 #4 | The wraith chassis says "one conversion or two normals disperses a wraith". In each of these, a jab or Κεραυνός then a launcher is already two normals, so the wraith is gone before the air conversion the table gives it. Either a launcher hit doesn't count as a normal, or the rule should say "two normals without a launch". **Your call.** |
| R1 #15 | `(landing) 30f` after a landed R1→f+2. Since the Rebound rule (2026-12-15), a landed R1→f+2 has no landing recovery. This fight predates that rule, so the beat (and W4's "bounce window expires unconverted") needs a rewrite |

Accepted as written but undefined: Stormform's AoE dispersing wraiths that had taken only one hit (R1 #37 W12, R2 #9, R2 #25), and the 30-health rebuild.

## What Zeus vs. Kronus showed (choreographed 2026-12-19)

The DRAFT from prose is replaced by a real choreography built in the sim: `fight-sim` produced the ledger, and the ledger was written back as claims, so `fight-validate --clock` checks every number. It passes. Jacob decided: Kronus dies a third time in Round 5; losers rebuild in full, winners regenerate up to 50; a whiffed Ἅρπαγος spends its gauge; the pit lip has four segments.

| Finding | Detail |
|---|---|
| Kronus at 0 gauge isn't harmless | b+2 (+8) → 13f throw is 5f effective, a guaranteed 61. Zeus leaves Round 1 on 39 |
| Every Kronus death pays him | +1 gauge per 3 health lost is +33 per death, and the gauge survives the rebuild: 90 after Round 1, 93 after Round 2 |
| One absorb per armoured move | A jab takes 27f in total, so only one fits in b+2's armour |
| Καταπίνω overkills | 127 gauge → 231 damage. The point is emptying the gauge, which Round 5 runs on |
| Round 5's Seal is paid for by Zeus | His 62 damage = 20 gauge = five seconds of Seal |
| Gap: the Seal's 10f exit when the gauge runs out | Not modelled. The state just ends, so the exit punish's timing isn't checked |

## What the crown fight showed (2026-12-19)

Fight Ledger No. 4.5, `Zeus vs. Leonidas — the crown fight`, beat tables approved 2026-12-14. The new Leonidas kit comes from his Tier 0–2 Move Grid.

- **Untimed, it passes** once two rules are settled. Jacob decided both on 2026-12-19:
  - **A parried attack costs 4%,** the same as a blocked one. This keeps Life 2's Collapse finish. It also means Ἀσπίς catching Zeus's jab (Life 1 #7) costs Zeus 4%, which the approved tables missed, so Zeus ends at Exhaustion 12, not 8.
  - **Rest and guard regen only pay out on neutral beats.** That means not while anyone is attacking, has an attack in startup, is in a vulnerable state (downed excepted) or is rebuilding (`rules.clock.neutralOnly`).
- **On the clock**, the Collapse finish now holds: Leonidas reaches 100 at #35. The guard break at Life 2 #10 is still 10 guard short, because Zeus regains about 10 over the neutral walks and dashes. Zeus vs. Bia improves the same way: its #29 guard break misses by 6 (it was 36), and Bia ends Spent at 81 (she was Winded at 86). Both fights stay pinned untimed, as approved.
- **Kit additions from the fight's Provisional Numbers:** Zeus's guard damage (light 4, heavies 10), d+2 damage 14, and a soft knockdown on his throw. Leonidas has a jump token `4`, which isn't on his grid, and `d` (crouch) is now a universal movement token.
- **Not modelled:** Hold's guard reflection and front arc, Ἐπιστροφή hitting both sides, Hold's 2%/s Exhaustion (set by an event), and Ὑπομονά, which is folded into universal regen.

## What Zeus vs. Zelus showed (2026-12-19)

Fight Ledger No. 5, beat tables approved 2026-12-15. The new Zelus kit comes from his Tier 0–2 Move Grid. Bia enters at the end.

- **It passes untimed** with these changes:
  - **Μίμησις (`kit.mimesis`).** A whiff punish or a Perfect Guard stores the opponent's move. R1 plays it back 2f slower, with the source's damage and hit result, and the slot survives death. Throws, states, movement and R1 moves can't be stored. The 20f whiff-punish window isn't checked untimed, so each whiff is used for at most one store.
  - **A plain jump (`effects: ["jump"]`)** makes the fighter airborne without spending the one Sky Step. Both Zeus and Leonidas have `4` now.
  - **A bare `—` resolve keeps the actor's last act,** so the whiff is still there for the punish to store.
  - **Damage rounds down** (Jacob, 2026-12-19; `rules.damageRounding: "down"`), as the Zelus tables do. 14 × 2.25 = 31, so Zeus goes into Bia on 36. In Zeus vs. Kronus this changes a few conversions by 1 and Καταπίνω to 230; its outcome is unchanged.
- **Notion fix:** #23 Zeus's blocked jab is −2 (his grid), not −1.
- **Conflict:** the fight uses R1→d+2 = 15, and the later 2026-12-19 estimate is 16. The kit keeps 16; Zelus dies either way.
- **Bia's tier:** the Bia fight has her at Tier 2, so this fixture does too.

## What the clock showed (Phase 2, 2026-12-19)

**Run forward already worked.** With every claim stripped, Zeus vs. Bia and Zeus vs. Wraiths produce the ledger the validator accepts, row for row. Claims were only ever checked, never used.

**Zeus vs. Bia on the clock** (`reports/zeus-vs-bia-clock.md`, all provisional numbers): the approved beats assume no time passes between them. With 60f-then-10/s guard regen, Zeus regains about 40 guard over the fight (77 → 59 at #11 becomes 78, and #23 is 60, not 19). **Bia's guard break at #29 never happens:** Zeus is at 36, not 0, so there's no stagger. With rest, Bia ends at Exhaustion 86 (Winded) instead of 95 (Spent), so her Spent +2f startups at #28–#29 don't apply. Momentum never decays: she makes contact too often. Zeus vs. Wraiths still passes on the clock.

**Your call:** the guard-break route needs one of these: slower regen (5/s, or a longer delay), regen only in neutral (not while attacking), or Zeus vs. Bia beats that let time pass less. The same choice decides how much Exhaustion matters at all, since rest clears it fast between exchanges.

## What Phase 3 showed (2026-12-20)

Zeus (Tier 1) vs. Bia (Tier 2) with no scripted inputs, 300 seeds. Every fight ends in a KO (about 1360f, 22 s) and the engine rejects none of the AI's steps. Per fight: about 0.5 clashes, 0.8 throw breaks and 1.7 landed throws, and every wake-up option comes up.

**Zeus wins 79%.** Reach explains most of it. Zeus's range lever is 10 and Bia's is unrated (5), so his light reaches 1400 mm against her 1200 mm. That's a band where only he connects. With Bia's range set to 10, Zeus wins 60%. **Bia's Notion levers rate only her forward dash.** Her movement needs rating before her balance means anything. *(Rated 2026-12-21: see Phase 4 prep.)* Zeus's new damage estimates add to it as well.

Jacob's calls (2026-12-20), now in the engine:
1. **Movement spends advantage by its frames,** and distance is real: a 1-D gap, reach, pushback, dashes and back dashes. Full 2D positions are still later.
2. **Oki is Tekken's,** not a meaty loop: no throws on the ground, only ground hits (provisionally d+ moves) reach a downed fighter, and the wake-up is a two-sided guess.
3. **Throw breaks:** the break frame sets the advantage, with frame 12 as 0/0. To stop mashing, the button must match and inputs before frame 6 don't count (both provisional).
4. **Damage estimates:** Zeus's f+1 7, d+1 5, u+1 6, b+2 10, air 1 5, air 2 11, R1→1 5, R1→f+1 7, R1→d+1 5, R1→b+2 10, R1→3 12. Kronus's f+1 9, d+1 7, u+1 8, air 1 8, air 2 14. All are in the kits and on the Notion grids.
5. **Clashes:** strikes whose active frames meet both cancel at 0/0, each paying a block's 4% (provisional).

Still provisional or open:
- **Ties that can't clash:** a parry beats a strike, and a strike beats a throw.
- **Rolls:** back roll 1200 mm / 30f, side roll 25f, stay down 20f. Get-up attacks (rising kicks) aren't in any kit.
- **The starting gap** of 2000 mm.
- **Assumed:** every attack is linear (no tracking data), and a back dash completes before the attack lands.
- **Not modelled:** the engine's interrupt check still ignores the interrupted fighter's plus frames. The AI uses the strict rule.
- **Not in the policy yet:** Sky Step routes, Stormform, held states, fights with more than two fighters, 2D positions.
- **Speed:** about 0.1 s a fight in the Debug/ASan build. Done for Phase 4 (2026-12-21): see below.

## What the trio fight showed (§6a, 2026-12-20)

Zeus vs. Ponos, Penia & Momus (Ledger No. 3), encoded from the tables approved 2026-10-18, **passes untimed**: every health, guard, Burden, condition and per-pair advantage claim matches. The fixture is `DRAFT` and not pinned as a golden. The choreography session owns it.

1. **Εξάντληση conflicts.** Ponos's grid (2026-10-19) says "no rest within ~2 widths of him". The ledger and the handoff say "no rest after three exchanges without moving". With no positions, the engine counts exchanges, so it switches on at Phase 1 #3, not Phase 2 #12 as the ledger says. Phase 3's sidestep clears it, and it comes back at #16. Untimed, it changes no numbers. **Needs Jacob:** pick one rule.
2. **Κενό is a net gain in neutral.** Under the provisional regen (+10/s after 60f without blocking), its −3%/s drain only bites while the target keeps blocking. On the clock, the trio fight's guard drifts 1–5 points high per beat, the same drift as Bia's #29 and the crown fight. Should a zone also stop regen?
3. **Ζυγός on a launched target.** The ledger's 16 × 2.25 = 36 means the Burden ×2.25 and the conversion ×2.25 don't stack. The engine takes the larger. Confirm.
4. **Third-party interrupts.** Penia interrupts Zeus's launcher aimed at Ponos by hitting Zeus. The engine now finds a pending attack by its attacker, not only by its target.
5. **Hits don't touch other pairs.** When Penia hits Zeus, his +5 on Ponos stays. That's what the ledger assumes (Phase 2 #1–#2). In the 3D game, hitstun would cost him that advantage. Worth a rule.
6. **"Special resource" for Want and the drains** means the first resource the fighter has at their tier. Zeus at Tier 0 has none (Storm Charge is Tier 4), so it's guard. The ledger's "no special resource counts as zero" reading lands Want the same way here, but it would land on a fighter at full guard, and this rule wouldn't.
7. **Leonidas** joins with `present: false`, takes Ζυγός via `bodyBlock`, and keeps the crown kit's 100 health (the trio fight flagged that he had none).
8. **Aspasia** is in as a Tier 0–2 kit with Numb. The Ledger (R1), registration, Exchange, Πρόσχημα and Λιποθυμία's Winded crumple aren't modelled yet. The First Revolt will need them.

## Phase 4 prep (2026-12-21)

Phase 4 now has its groundwork: a no-report path (`ledger: false`), a core `runBatch`, and `fight-batch`, which splits seeds across threads. A Release build plays about 7,000 Zeus vs. Bia fights a second on 4 threads (0.14 ms each). The Debug/ASan build takes about 130 ms. The totals are identical at any thread count and in either build. `batch_golden_zeus-vs-bia` pins 200 seeds, so a rules, kit, profile or AI change that moves the balance fails the test until it's re-pinned.

The batch reproduces Phase 3: Zeus wins 78.7% of seeds 1–300 (95% CI 73.7–82.9%). Over 10,000 seeds the edge is a little smaller: **Zeus wins 75.1% (95% CI 74.3–76.0%)**. Every fight ends in a KO, with no illegal steps. 300 seeds was too few to call the rate closer than ±5 points.

### Bia's movement rated (Jacob, 2026-12-21)

Bia's levers are now rated from her design (Move Grid, System Archetype Context): walk 4, forward dash 3, back dash 1, sidestep 2, run 4, air 3, range 4, pushback 3. Burst 3 and acceleration 4 are guesses, as Zeus's and Kronus's are. Her AI profile no longer sidesteps or back dashes. She walks in, and when minus she blocks or swings.

- **Zeus now wins 91.0% (95% CI 90.5–91.6%, 10,000 seeds)**, up from 75%. Setting one lever at a time back to 5 shows sidestep (→ 82.8%) and back dash (→ 87.0%) doing most of it. Air, run, acceleration and walk change nothing, because the AI never jumps or runs and distance is 1-D.
- **The ratings aren't the gap. Her gameplan is.** The AI doesn't play the way she's meant to win: absorbing with armour to feed Momentum, the Βάρος power crush, and denying disengagement. Most of those tools are past Tier 2 or not in her kit yet.
- **Zeus vs. Bia still passes.** #33 is out of range by 27f (was 26f): her light now reaches 1,160 mm, not 1,200. Fresh, she still makes it (22f). `reports/zeus-vs-bia-clock.md` is regenerated. It had also drifted since Phase 3, with the same verdict.

## Phase 4: damage by move, sweeps, and a parry fix (2026-12-21)

**Parry reach fix.** The Zeus mirror raised 1,118 illegal fights in 4,000. Zeus's b+1 parry (1,400 mm reach) was checked against its own reach when it caught a 1,700 mm heavy from 1,600 mm away. A parry now connects wherever the strike it catches reaches. With the fix, the mirror is **50.0% vs. 50.0%** (4,000 seeds) with no illegal fights, which is a good sanity check on the AI. Zeus vs. Bia never reached the bug, so its numbers are unchanged.

**Damage by move.** `fight-batch` now reports which inputs deal the damage. Zeus vs. Bia, 2,000 seeds:

| | Top move | Share | Hit rate | Next |
| --- | --- | --- | --- | --- |
| Zeus | d+2 | 54.2% (22.8 a hit) | 69.4% | 1+2 12.1%, 2 7.4%, u+2 7.0% |
| Bia | 1+2 | 30.4% (19.7 a hit) | 53.4% | 2 23.4%, 1 9.5% |

- **Zeus's d+2 is over half his damage**, and it lands 69% of the time it's thrown. It's the first move to check when his win rate looks high.
- Bia's mid-range tools (f+2, f+3, d+2, u+2) land only 11–19% of the time.

**Sweeps.** `--set` changes one profile, kit or rules value, and `--sweep` plays the batch once per value. Bia, 2,000 seeds each:

- **Sidestep weight** (`bia.profile.neutral.sidestep`): Zeus wins 90.9% at 0, 92.5% at 10, 93.6% at 20 and 95.3% at 40. With her rating of 2, sidestepping only hurts her.
- **Sidestep rating**, with her sidestep weight at 20: Zeus wins 93.6% at rating 2, 85.2% at 5 and 77.2% at 8. The rating decides whether the tool is worth using at all.
- **Punish rate** 50 → 90: Zeus wins 93.2% → 91.6%. That's within the noise at 500 seeds.

Not done yet: matchup grids (every kit × tier in one run, which needs AI profiles beyond Zeus and Bia), two-value sweeps, and anything beyond 1v1.

## What archetype testing showed (2026-12-21)

`fight-archetypes --seeds 3000`: each kit played as each of six archetypes against the other four kits, which stay on the `baseline` profile. That's 12,000 fights a cell. Intended archetypes come from each character's System Archetype Context in Notion: Zeus whiff-punisher/fundamentalist, Leonidas fundamentalist/whiff-punisher, Bia brawler (Momentum Brawler), Kronus grappler (Grappler / Space Control Keeper), and Zelus whiff-punisher (his Read-Based Technician is mapped here, since Μίμησις stores on whiff punishes and Perfect Guards).

| Kit | brawler | fundamentalist | grappler | trickster | whiff-punisher | zoner | Verdict |
| --- | --- | --- | --- | --- | --- | --- | --- |
| Zeus 1 | 57.2 | 55.5 | 63.1 | 67.9 | **61.1** | 69.6 | MISS: #4, behind zoner |
| Bia 2 | **24.9** | 70.3 | 49.0 | 69.3 | 84.7 | 73.4 | MISS: #6 of 6 |
| Leonidas 2 | 20.3 | **48.4** | 35.3 | 58.1 | 71.8 | 64.8 | MISS: #4, behind whiff-punisher |
| Zelus 2 | 25.3 | 62.5 | 43.3 | 66.3 | **80.4** | 67.2 | FITS |
| Kronus 2 | 76.2 | 79.3 | **81.1** | 73.9 | 76.5 | 86.4 | MISS: #2, 5 points behind zoner |

Kit fit: Kronus tops the grappler column, and Zelus is second in whiff-punisher (behind Bia). Leonidas is last in every column.

**What it means.** The test runs, and most of what it shows today is about the simulator and the frame data, not about the archetypes:

- **Passive play wins for every kit.** Whiff-punisher and zoner top almost every row, and brawler is near the bottom for every kit but Kronus. Against an opponent that never sidesteps or back dashes, the pattern holds (Bia brawler 34.5%, Bia whiff-punisher 87.2%). Evasion isn't the whole story.
- **No strike in any kit is plus on block.** Bia's best is −2 (her jab), and most of her heavies are −8 to −12. With 8–9f jabs, almost any blocked heavy can be punished. A profile that never retreats can't win on that grid. **This is a real kit finding for Bia: the Move Grid has no safe pressure for a Momentum Brawler.** Her Βάρος Power Crush and Gravity Well aren't modelled, so it isn't decided yet.
- **Kronus at Tier 2 beats everyone** as every archetype. Either he's overtuned against this roster or Tier 2 isn't a fair tier to test him at. He's Tier 10 in the prequel fight.
- **Leonidas plays without his core.** Hold, its guard reflection and Μολὼν Λαβέ aren't modelled (see the crown fight), so a fundamentalist Leonidas is a spear and a block button.
- **Sidesteps evade every attack** (`ai.sidestep`: all attacks are linear). That makes whiff-punisher and trickster stronger than they would be with tracking moves.

**Fixed in the AI along the way** (each predates this work; only the new kits and profiles hit them):

- A parry caught a strike without checking reach, so a parry could "land" from 1460 mm with 1400 mm of reach. Now a strike that falls short whiffs on both sides, and a strike that outranges the parry lands.
- A fighter knocked down during Collapse took a free hit from a move that can't hit a downed fighter. Only ground hits count now.
- A dash that tipped the dasher into Spent was planned with the normal dash distance. The view now reports the Spent distance when the dash's Exhaustion cost reaches Spent.

Zeus vs. Bia on its own profiles is unchanged: every golden still matches.

**Still open:** 74 of the 360,000 fights in the sweep have an illegal AI step. The AI predicts landing frames before it emits the first step, and that step can tip a fighter into Winded or Spent and change the startup. Fixing that means resolving each step against the engine before choosing the next. `fight-archetypes` reports the count and exits 1, and `fight-batch` lists the seeds.

**Update, same day: the gaps above are closed.** See "What closing the simulator gaps showed" below.

**Next, for meaningful verdicts (as first written):** give pressure kits plus or safe frames, or model Power Crush and armour so pressure can work. Model Hold for Leonidas. Add tracking (or a per-move `tracks` flag) so sidesteps don't beat everything. Pick the tier to test Kronus at. Then rerun, and only then read MISS as "the kit doesn't fit".

## What closing the simulator gaps showed (2026-12-21)

Fixed: armour and evasive frames (the AI never used them, and the engine never read them), timed back dashes, Leonidas's Hold, a tracking flag, Bia's movement ratings from Notion (Jacob, 2026-12-21), and the stale-state choices behind most illegal AI steps. Details are in SCHEMA.md §3f.

| Kit | brawler | fundamentalist | grappler | trickster | whiff-punisher | zoner | Verdict |
| --- | --- | --- | --- | --- | --- | --- | --- |
| Zeus 1 | 65.0 | 60.8 | 68.2 | 71.9 | **54.3** | 66.9 | MISS: #6, behind trickster |
| Bia 2 | **22.0** | 31.8 | 36.6 | 23.4 | 18.8 | 27.0 | MISS: #5, behind grappler |
| Leonidas 2 | 32.3 | **50.0** | 42.4 | 63.9 | 73.8 | 71.0 | MISS: #4, behind whiff-punisher |
| Zelus 2 | 36.2 | 70.9 | 51.6 | 70.9 | **82.8** | 74.6 | FITS |
| Kronus 2 | 83.8 | 83.3 | **87.7** | 77.4 | 66.5 | 83.8 | FITS |

`fight-archetypes --seeds 3000`, 12,000 fights a cell. Kit fit: Kronus tops grappler and Zelus tops whiff-punisher. 60 of the 360,000 fights have an illegal AI step (was 74, and 3,276 before the first fixes).

- **Zoner no longer wins everything.** That came from the instant back dash. Kronus and Zelus now play best as their own archetypes.
- **Bia is last in every column.** Her rated movement (range 4: 1160/1340 mm reach against Zeus's 1400/1700) and no plus frames leave her losing at range and losing on block. Zeus vs. Bia on their own profiles is 87.8% Zeus over 2,000 seeds. Notion recorded 91% after the ratings, and her armour now takes some of that back. **This is the clearest kit finding: Bia's grid has neither the reach nor the frames for a Momentum Brawler.** Gravity Well and Momentum-fed speed aren't modelled, and they're what would let her close the distance.
- **Zeus plays worst as a whiff punisher.** Played that way he spaces, sidesteps and waits, and with every move linear his opponents whiff into sidesteps, but his punishes are short. He does best as a trickster or grappler.
- **Leonidas uses Hold** (R1 is 7.5% of his inputs as a fundamentalist, with no illegal steps), but as a fundamentalist he still wins only 50%. Blocking costs more than it gains under these frames. The 20f Hold recovery and the front arc aren't modelled.
- **Tracking decides a lot.** With `tracking.roles: ["heavy"]`, Zeus's best archetype goes from trickster to brawler, Bia's brawler rises 14 points, and Zelus and Leonidas switch to zoner. The default stays "nothing tracks" until the move grids say which moves do. **That is the biggest open input.**

The approved fights still pass: Zeus vs. Bia (#33 now reads "closes 840 mm in 16f, then 1 at 11f: 27f > 25f", as Notion has it), the crown fight (Hold ends when Leonidas moves, and on the clock its 2%/s is timed, which cuts the clock report's Exhaustion mismatches from 19 to 16), Zeus vs. Zelus, Zeus vs. Wraiths, and Zeus vs. Kronus on `--clock`. Goldens were re-pinned for those changes only.

**Still open:** which moves track. Bia's Gravity Well and Βάρος (a Power Crush on her block; her armour on `2` and R1 is in). Hold's 20f recovery. The last 60 illegal fights (about 1 in 6,000) are mostly Kronus's Seal moves. Both fighters choose at once, but their steps run one after another, so the first step's time can run out his Seal or gauge before his own step lands. The rest are same-frame parry and strike timings, and a Collapse that starts between the two steps.

## Reads: why turtling looked dominant (2026-12-21)

Played as rushdown, turtle, counter or balanced against an opponent on its own profile, every kit won most as a turtle, Bia included (28% as a turtle, 7.5% as rushdown). It wasn't the rules. Gameplan against gameplan, each mirror plays like rock-paper-scissors. In the Zeus mirror, turtle beats rushdown 70%, a throw-heavy grappler beats turtle 56%, and rushdown beats grappler 72%. Every AI plan was fixed, and against a fixed plan the one best counter always wins. The hand-written profiles attacked into blocks often enough that turtling was that counter.

**Fix: reads.** Each fighter now tracks what the opponent chose in each situation and shifts its mix toward the counter (`adapt` 50, provisional). Mirrors stay near 50%, and turtling no longer wins everywhere: in the Bia mirror it's now the worst plan, because a reading opponent throws.

Merged with the archetype-testing branch, reads leave its verdicts as they were (`fight-archetypes --seeds 3000`):

| Kit | brawler | fundamentalist | grappler | trickster | whiff-punisher | zoner | Verdict |
| --- | --- | --- | --- | --- | --- | --- | --- |
| Zeus 1 | 63.4 | 61.8 | 67.3 | 68.0 | **50.2** | 65.5 | MISS: #6, behind trickster |
| Bia 2 | **18.7** | 28.7 | 25.9 | 20.7 | 14.2 | 29.1 | MISS: #5, behind zoner |
| Leonidas 2 | 34.3 | **45.3** | 36.2 | 56.4 | 71.4 | 62.6 | MISS: #4, behind whiff-punisher |
| Zelus 2 | 42.3 | 71.9 | 54.5 | 69.4 | **84.2** | 75.1 | FITS |
| Kronus 2 | 80.7 | 80.5 | **81.5** | 74.3 | 58.4 | 81.3 | FITS |

So the misses are kit findings, not a passive-play artefact. Illegal AI steps fell from 60 to 30 in 360,000.

**A parry beats a strike that outranges it** (Jacob, 2026-12-21). Every move has a reach. If a strike reaches farther than the parry, say a 1,700 mm heavy thrown from 1,600 mm at a 1,400 mm parry, the parry still catches it, because the strike came to the parrier. The engine and the AI now both work this way. The archetype branch had the AI let such a strike land; that's removed. A strike that falls short of the parrier still whiffs, and so does the parry. Leonidas, the other kit with a parry, gains 1–2 points per archetype. Nothing else moves.

## Parries: window, whiff, range and filters (Jacob, 2026-12-21)

The four parry types Jacob named can now be written into kits (SCHEMA §3g):

| Type | How |
| --- | --- |
| Yoshimitsu flash: very fast, tiny range | low `startup`, small `catchRange` |
| Jin: slower, catches almost anything | higher `startup`, no filter |
| Raven: catches anything, long recovery | the parry's on-hit numbers (little or no advantage), long `whiffRecovery` |
| Kicks only, punches only, highs and mids | `catches.limb` / `catches.height`, with strikes tagged `limb` / `height` |

From the kit notes: Zeus's b+1 now has `catchWindow` 3 and `whiffRecovery` 24, and Leonidas's Ἀσπίς has `catchWindow` 8.

**A written parry is timed, so the window doesn't fail approved fights.** First built so a strike landing after the window was illegal, the check failed four parries in the approved fights: Zeus parries 12f, 18f and 24f strikes with a 3f window from frame 7. Those fights are right, since the parrier presses the parry late enough. The window now only binds the AI's blind guesses, and the AI catches slow strikes by reaction.

What it changed (`fight-archetypes --seeds 3000`): parries are a gamble now. In the Zeus mirror with heavy parry use, blind parries miss about half the time. Zeus vs. Bia on their own profiles goes from 83% to 77%. Zeus as a fundamentalist drops 6 points (62 → 56) and Leonidas as one drops 4 (45 → 41), since both lean on parries. The verdicts don't change. Kronus is now within noise between brawler and grappler. Illegal AI fights: 25 in 360,000 (was 33).

**Still needed from the Move Grids:** which strikes are punches or kicks and which hit high, mid or low. Every parry catches everything until they say. Zeus's R1→b+1 has no window in its notes, so it uses the rules default (3f).

## MES: reweighted for a game without strings (2026-12-28)

MES computes from the kits (`fight-mes`, SCHEMA.md §3i). The Move List Creation Guide's formulas were written for strings. On today's kits they were nearly a damage score (0.93 correlation with the damage part): startup was 3% of the points and frame advantage wasn't scored. Jacob asked for both, and for complexity to be judged on the kit.

**How the weights were set.** Six roster kits on the baseline profile, 1,200 seeds a matchup. One property was changed on every strike and throw of one kit at a time, both ways. Average change in win rate:

| Change | Win points per unit |
| --- | --- |
| Startup, 1 frame | 6.2 |
| Damage, 1 point | 2.4 |
| On block, 1 frame | 0.4 |
| Whiff recovery, 1 frame | 0.4 |
| On hit, 1 frame | 0.2 |
| Guard damage, 1 point | 0 (these fights never turn on a guard break) |

**Independent check.** Each move was removed in turn, and the kit's drop in win rate taken as the move's worth. Rank correlation with MES over 64 moves: 0.00 with the guide's formulas, 0.33 with the new ones. Better, and still modest. Zelus's 1+2 was left out: removing it raises his win rate by 22 points, which looks like the AI's throw choices and not the move.

| Kit | Average MES | Systems | Win rate, baseline profile |
| --- | --- | --- | --- |
| Kronus T2 | 86.6 | 3 | 69.9% |
| Bia T2 | 84.5 | 1 | 18.2% |
| Leonidas T2 | 83.9 | 1 | 29.5% |
| Zeus T1 | 81.4 | 1 | 46.6% |
| Zelus T2 | 79.5 | 1 | 47.9% |
| Hermes T2 | 79.1 | 2 | 73.9% |

1. **All six are in band and none earns a complexity allowance.**
2. **A kit's average MES still doesn't predict its win rate.** Hermes is lowest on MES and highest on wins. Movement and R1 aren't scored. Use MES to compare moves, and `fight-batch` to compare kits.
3. **Limits.** The weights come from the baseline AI, which never uses air moves or breaks guard. Re-measure them when it does.
4. **The per-move complexity tax is gone.** It was there to hold down overstuffed moves, and its Notion formula had lost its denominator. Complexity is now an allowance on the kit: +2 average MES per system past three, up to +10.
5. **Demeter** declares her seasons and seeds in `systems`, because MES can't read them from the other fields. She's the only kit with an allowance: +2 at Tier 2, +8 at Tier 6. She averages 82.6 at Tier 6 and doesn't use it.

## Demeter, Tiers 0–6 (2026-12-28)

Kit from her Notion Move Grid, with Jacob's Dec 28 changes: floor seeds last 600f, Θερισμός hits downed targets, "KD" means soft KD, Harvest Claim's seed survives a season turn, Hoarfrost starts in 24f (was 18f), and a 4 m keep-out poke on u+1. Rules are in SCHEMA.md §3j. Zeus, Leonidas & Aspasia vs. Demeter passes on the clock. Jacob approved it on Dec 28 and it's pinned (`golden_` on `--clock`, and `sim_golden_`).

Win rate against Zeus Tier 1 (AI):

| Tier | 0 | 1 | 2 | 3 | 4 | 5 | 6 |
| --- | --- | --- | --- | --- | --- | --- | --- |
| 18f Hoarfrost, no u+1 | 48.6% | 71.0% | 73.6% | 75.0% | 75.5% | 74.3% | 77.7% |
| **24f Hoarfrost and u+1 (now)** | 50.2% | 46.2% | 46.0% | 44.5% | 41.9% | 47.0% | 52.4% |

1. **Πάχνη (Hoarfrost) was what made her strong,** at 55% of her damage at Tier 1. Slowing it to 24f and adding the u+1 poke puts her at 42–52% against Zeus, by tier.
2. **Hermes beats her badly** (she wins 9% at Tier 2). He also beats Zeus 94% of the time: see his section.
3. Caveat: the AI rarely sidesteps, and a sidestep beats Hoarfrost. A person would do better against it.

**Guesses, missing from Notion:** recovery on every attack (12f + frames minus on block, +4 on whiff), landing frames, movement ratings, Σπορά's 16f recovery, guard damage on Summer thorns, and u+1's name, hit advantage and guard damage.

**Not in Demeter's own rules:** blocking in Leonidas's Hold no longer costs him guard (his Move Grid), and Aspasia has her R1 glyph, with no armed attack yet.

## Demeter as a zoner (2026-12-28)

**Rule changes (Jacob, 2026-12-28).**

- **A strike on a staggered fighter knocks them down** (or into the wall). Hoarfrost at 18f had been an infinite: 171 of 190 openings ran to 8 hits or more. It can't loop at any startup now, and 18f and 24f are 2-3 points apart against Zeus.
- **Floor seeds have a 20f fuse** (provisional). Sidestep clear times: Hermes 7f, Zelus 10f, Zeus 15f, Demeter 16f, Bia 20f. Kronus never clears one by sidestep (360 of the 400 mm needed). His armour is the compensation, and he can still walk clear.
- **The arena is 20 m edge to edge** (the Greek Arena), so nobody backs away forever.

**Demeter's win rate** (24f Hoarfrost, 10,000 seeds):

| Against | Default AI | Spacing 60 |
| --- | --- | --- |
| Zeus T0 (Demeter T0) | 49.6% | 32.3% |
| Zeus T1 (Demeter T1) | 39.1% | 21.2% |
| Zeus T1 (Demeter T6) | 50.5% | 32.1% |
| Zelus T2 | 12.5% | 4.7% |
| Kronus T2 | 33.6% | 43.2% |
| Leonidas T2 | 55.4% | 23.5% |
| Bia T2 | 63.7% | 70.8% |
| Hermes T2 | 5.2% | 1.4% |

**A skilled Demeter** (AI tuned to win, Tier 1, against three Zeus styles that weren't tuned back): 76.5 / 70.5 / 66.1% at 24f, and 80.9 / 74.7 / 69.0% at 18f. Before these changes she won 98.9 / 96.0 / 90.3%. One search per setup, so read these as rough.

**A Zeus tuned against that Demeter** holds her to 22.2% (24f) and 20.6% (18f). A skilled zoner beats players who haven't learned the matchup and loses to one who has, so there's no case for a nerf yet. Hermes and Zelus are the opposite problem: they beat her heavily.
**Approved fights that change.** Three fights have a strike landing on a stagger. Winners and every health total stay the same. Jacob merged the edits (#18), and the Notion ledgers match:

- **Zeus vs. Bia**, The Pit #30: Bia's u+1 is now a soft KD (+3, was +1). Zeus quick-rises.
- **Crown fight**, Life 1 #8 and Life 2 #11: Leonidas's Δόρύ is now a soft KD (+3, was +6). Zeus quick-rises.
- **Week 3**, #17: Leonidas's Δόρύ knocks Demeter down, so she quick-rises before f+R1. Her guard runs 3-4 higher after that.

**Still open:** 1 illegal fight in 10,000 for Demeter vs. Kronus with spacing on. The default AI still ignores distance.

## Presses (2026-12-28)

Jacob's rules. Mashing takes 2f off a stagger for each **frame** with a press, so slapping every button at once is worth 2f, not 16f. Still pressing on the way out throws an attack and leaves the masher open. A block on the exact frame also stops a strike. On any hit, a frame-perfect press gets some health back.

| Masher | Free on frame | What's still guaranteed off a 20f stagger |
| --- | --- | --- |
| One press every 4f (typical) | 14 | Strikes up to 14f, and grabs |
| One press every 2f, 5 presses (expert) | 10 | Strikes up to 10f, and grabs |

**Kronus's f+2 into his 18f grab still lands.** Free on frame 10 leaves 8f: too short for a 9f jab, and only Hermes sidesteps clear in time (7f). Anyone who's out can try to break the throw.

Win rates over 8,000 seeds, both sides alike ("expert" over-presses 5% of the time, "wild" 80%):

| Matchup | No presses | Typical | Expert | Wild |
| --- | --- | --- | --- | --- |
| Kronus vs. Zeus (T2) | 63.0% | 62.7% | 64.0% | 63.3% |
| Kronus vs. Bia (T2) | 86.1% | 85.2% | 87.0% | 86.6% |
| Kronus vs. Leonidas (T2) | 86.0% | 85.8% | 86.8% | 84.7% |
| Kronus vs. Hermes (T2) | 33.8% | 32.9% | 35.1% | 34.3% |
| Leonidas vs. Zeus (T2) | 39.6% | 39.5% | 37.0% | 42.1% |
| Demeter vs. Zeus (T1) | 38.1% | 39.5% | 38.0% | 37.4% |
| Zeus (T1) vs. Bia (T2) | 76.6% | 76.5% | 76.5% | 76.5% |

**Provisional:** 25% of the damage back, and a masher can't also time a press.

**Fixed on the way:** emitted AI fights left out `resolves` and `counterHit`, so some replays lost a delayed hit.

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
11. **Conditions vs. stages.** Only Spent counts as a condition, but the fight writes "Winded" the same way. The validator records both as tags. Condition counting now excludes Winded and Collapse (`rules.conditions.countExcludes`).
12. **Mob and team fights.** Wraith beats name the wraith (W1, W2…) but not who Zeus targets when he swings; I inferred it from the next beat. A Target column would make this mechanical. Area hits ("W11, W12 and three more") are supported, but Stormform's enhanced damage is undefined.
13. **No rule for multiple attackers in startup at once.** All frame data is 1v1 (the Wraiths fight flags this itself).
14. **Rebuild budgets have no numbers.** The Wraiths fight sets Zeus to 30; the Kronus prose gives none, so the fixture sets 100 and says so.
15. **Kronus:** the Seal entry cost, gauge from damage taken, Meter on block, and whether Ἅρπαγος keeps meter on a whiff are all unwritten. Strikes have no damage values.
16. **Χρόνος and chain grabs.** The prose's stack count only works if Ἅρπαγος isn't a grab and Δεσμός follow-ups don't add stacks. The kit encodes it that way; confirm.

## Hermes (2026-12-28)

Kit from his Notion Move Grid, Tiers 0–2, with an AI profile. **Zeus (T1) vs. Hermes (T2), 10,000 seeds: Hermes wins 94%**, 0 illegal, 0 stalled. The ledger wants Zeus to win No. 9, but that fight is choreographed, so this is a balance finding, not a blocker.

| Change (4,000 seeds) | Hermes wins |
| --- | --- |
| As approved (sidestep 7) | 94% |
| Sidestep 5 / 4 / 3 / 2 | 90 / 83 / 75 / 65% |
| Never sidesteps | 86% |
| …and never back dashes | 75% |
| …and never teleports | 59% |

- **Why:** sidestep 7 clears a linear attack on frame 7, before any 9f jab can land, and no move tracks yet (`rules.tracking.roles` is empty). His back dash leaves jab range on frame 6. Each dodge is a guaranteed launcher punish. At sidestep 4 he clears on frame 12, so jabs catch him again.
- **Read the size of it loosely.** The AI guesses at the moment of attack, and there are no tracking moves, get-up attacks or 2D positions. The direction is clear, the exact percentage isn't.
- **The teleport beats a 9f jab thrown at the same moment** (it lands on his first gone frame). Jabs catch it only when he's minus or already late.
- **Best launcher route is 42**, not 37: f+2 converts into f+2 (13 + 29).
- Not modelled: side teleports, low-crush, b+1's step back.

## Not done (next, here)

- **Notion exporter.** Read a character's Move Grid page and a Fight Ledger row into these JSON files. The table shapes are regular, but the gaps above (especially 3, 4 and 1) need a convention first.
- **Choreography skill hook.** Have `unbounded-fight-choreography` emit the fight JSON alongside its beat tables and run the validator before writing Validation Findings.
- Not checked yet: landing recovery, whiff punish windows (`whiffRecovery`), the armour-frame timing of trades, the Perfect Guard 4f window itself (needs timing), and Layer armour removal in practice (Bia never reached Layer 1).
