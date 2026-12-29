# Schema

Three JSON files go into a validation: **universal rules**, one **kit** per fighter, and the **fight**. All are `schemaVersion: 1`. C++ definitions are in `core/include/unbounded/types.hpp`; this file is the readable version.

Notation follows the Notion grids: `1` Light, `2` Heavy, `3` Special, `4` Jump, `R1` Character Action, `1+2` Throw, with `f+ d+ u+ b+` directions, `air 1`, and `R1→X` for Sky Step follow-ups. Inputs are matched **as exact strings**.

---

## 1. Universal rules (`fixtures/rules/universal.json`)

From 💥 Combat State System. Applies to everyone.

| Field | Meaning |
| --- | --- |
| `conversionMultiplier` | Damage multiplier for a hit on a convertible vulnerable state (2.25) |
| `states.<name>` | Vulnerable states: `window` (frames, `null` = none), `convertible`, `rangeGated`, `carryRange` (`null` = undefined) |
| `terminal.<name>` | `softKD`, `hardKD`, `wallBreak` → attacker's frame `advantage` |
| `perfectGuard` | `windowFrames`, `guardDamage`, `advantage: "asBlock"`, `worksOnThrows` |
| `guardBreak` | Which state a break causes (`stagger`) and what guard refills to (`refill`) |
| `guardRegenPerSecond` | `null` = undefined (validator assumes 0 and warns) |
| `craterBounceStillBounces` | 2026-12-15 rule: a bounce that opens a crater still gives the bounce state |
| `recoveryPenaltyAffectsAdvantage` | If true, a stage's `recovery` frames make the attacker's block/hit advantage worse |
| `exhaustion` | Costs (`whiff`, `blocked`, `dash`), rest values, and `stages` (`min`, `recovery`, `startup`, `cannotAct`) |
| `movement.<token>` | Inputs that aren't kit moves: `walk in`, `dash`, `guard`, `quick-rise`, `(landing)`, `—` and so on. `exhaustion: "dash"` charges the dash cost; `guarding` marks a hold; `landing` checks the last air move's landing frames (and flags landing after a Rebound) |

## 2. Kit (`fixtures/kits/<id>.json`)

One per character, from that character's **Move Grid** page.

| Field | Meaning |
| --- | --- |
| `id`, `character` | Fight files refer to the `id` |
| `status` | `from-notion`, `DRAFT` or `test` |
| `source` | Notion page title, URL, last edit |
| `health.max`, `guard.max` | Usually 100 |
| `resources.<id>` | Character resources (Bia's `momentum`, Zeus's `stormCharge`, Kronus's `gauge`): `minTier`, `min`, `max` (`null` = uncapped), `start`, `events`, `eventsInState` (overrides while in a state), `undefinedEvents` (warn when they'd apply), `decay`, `resetsAtRoundStart`. Event keys: `hit`, `absorb`, `blocked`, `perfectGuarded`, `grab`, `convert:<state>` are **this fighter's attacks**; `perfectGuard` is **this fighter defending** |
| `layers[]` | Threshold unlocks: `level`, `resource`, `threshold`, `minTier`, `damageBonus` (0.08 = +8%), `armourRemovedFrom` |
| `respawn` | `minTier`, the `input`, and what it `restores`: `health`, plus optional `guard` and `exhaustion` (a full rebuild sets all three). Gauge and stacks are untouched |
| `koByHits` | KO by hit count instead of health: `{ conversion: 1, normal: 2, label: "dispersed" }` (wraiths) |
| `states.<id>` | Named states entered by `enterState:<id>`: `name`, `costPerUse` (input prefix, resource, amount: Stormform's 25 per `R1→`), `exitBelow`, `drainPerSecond` (reported, not computed), `aoe` |
| `inflicts[]` | Stacks put on opponents (Χρόνος): `key`, `label`, `on: "grab"`, `amount`, `max`, `startupPerStack`, `doubledInState`, `persistsThroughDeath` |
| `gaps[]` | Free text. What the Notion page leaves undefined |
| `moves[]` | See below |

### Move

| Field | Meaning |
| --- | --- |
| `input` | Exact notation. Several moves may share an input (variants). The first one whose tier and `requires` pass is used |
| `tier` | Lowest tier that has it |
| `kind` | `strike`, `throw`, `parry`, `movement` (e.g. Sky Step), `state` (e.g. Rebound, Respawn) |
| `startup` | Frames. A number, `{ "ground": 6, "air": 1 }`, or `null` |
| `onBlock`, `onHit` | Frame advantage (numbers). Leave `onHit` out when the hit causes a state |
| `hitState` | `launch`, `crumple`, `groundBounce`, `wallSplat`, `stagger`, `softKD`, `hardKD`. `counterHitState` for counter hits |
| `damage`, `guardDamage` | `null` = undefined (validator warns and uses 0) |
| `armour`, `evasive` | `[firstFrame, lastFrame]` |
| `carry` | Widths carried on hit |
| `wall` | Present if the move can wall splat. `range` = splat range in widths, `null` = undefined |
| `landing`, `whiffRecovery` | Frames. For reference, not checked yet |
| `requires[]` | `{type:"airborne"}`, `{type:"bodiless"}`, `{type:"afterHit", input}`, `{type:"afterPerfectGuard"}`, `{type:"minResource", resource, amount}`, `{type:"inState", state}` |
| `cost` | `{ resourceId: amount }`, deducted on use. `stateCost` overrides it per state (Ἅρπαγος costs 20 in Seal). `costUndefined` = Notion names a cost with no number |
| `onHitGain` | `{ resourceId: amount }` gained on connect (Kronus's Meter column) |
| `grab` | Counts as a grab on connect (default: true for throws). Drives `grab` events and `inflicts` |
| `airTargetOnly` | Only connects on an airborne target (Ἅρπαγος, the reactive air grab) |
| `damagePerResource` | Adds `perUnit` × the whole resource, then empties it (Καταπίνω: 40 + 1.5/meter) |
| `effects[]` | `enterAir` (one per airborne sequence), `land`, `resetAirLimit`, `respawn`, `enterState:<id>`, `exitState:<id>` |
| `hitEffects[]` | `rebound`: on hit, stays airborne and unlocks `Rebound` |
| `provisional[]` | Which fields are provisional numbers |

## 3. Fight (`fixtures/fights/<id>.json`)

One per Fight Ledger row, from its beat tables.

| Field | Meaning |
| --- | --- |
| `id`, `title`, `no`, `status`, `source` | `no` is the Fight Ledger No. |
| `rules` | Path to the rules file (relative to the fight file) or inline |
| `roundMode` | `phases` = the rounds are beats of one continuous encounter (nothing resets, as in the Notion tables). `rounds` = game rounds (`resetsAtRoundStart` resources reset) |
| `fighters[]` | `id`, `kit` (path or inline), `tier`, `start` (`health`, `guard`, `exhaustion`, `resources`, `conditions`). Optional: `count` (a mob: `W` × 27 → W1…W27), `group` (summarised together, never targeted by its own members), `name`, `resources` (fight-only resource definitions, e.g. a lifetime unlock counter), `tierUp` (`{ resource, at, tier }`) |
| `arena` | `strata[]` (`layer`, `crackLimit`), `sections` (`layer`, `cracks`, `state`, `lip`), `walls` (`intact` / `marked` / `broken`). A section that craters drops a layer, resets cracks, and creates its lip walls: `lip` is a list, or a map from the new layer to a list (default `<section>-lip`) |
| `rounds[]` | `name`, optional `sets` (values applied first: rebuilds, recovery budgets, reported as warnings) with `setReason`, start `claims` and `arena` claims, `steps[]`, optional `end` text. After a round with a KO or `sets`, everyone's position resets (grounded, no vulnerable state) |
| `status`, `draftNote` | `DRAFT` fixtures carry a banner in reports |
| `final` | Claims checked after the last step |

### Step

| Field | Meaning |
| --- | --- |
| `n` | Beat number from the table |
| `actor` | Fighter id. Omit for a narration-only step (events and claims only) |
| `target` / `targets` / `extraTargets` | Who an attack hits. Defaults to the only opponent outside the actor's group. `targets` + `extraTargets` = an area hit (needs an `aoe` state) |
| `expect: "empty"` | The input is meant to be an empty slot; fails if the kit has it |
| `inferred` | The input was inferred from prose. Problems on these beats are marked ≈ |
| `input` | One or more tokens, comma-separated, in order: `"dash, f+3"`, `"rise, dash"`. Each token is a `movement` key or a kit move |
| `startup` | The table's **Frames** column. Compared with kit startup plus stage modifiers |
| `at` | The actor's frame advantage when the step starts ("At +8") |
| `outcome` | Outcome of this step's attack: `hit`, `block`, `perfect-guard`, `whiff`, `absorbed` |
| `resolves` | The outcome of a still-pending attack (an attack with no `outcome` stays pending). On the attacker's own later step (`"—"`) it settles their own; on a defender's step, the one aimed at them; `resolvesFor` picks explicitly |
| `interrupts` | The actor's attack beats the pending attack. Timing is checked |
| `conversion` | Asserts the hit is a conversion (optional; conversions apply automatically on convertible states) |
| `counterHit` | Uses `counterHitState` |
| `env` | `section` (floor for a ground bounce), `wall` (wall for a splat), `terminal` (state to use when the kit has none, or after a conversion) |
| `adv` | Frame advantage after the step, per fighter ("B −3") |
| `claims` | Ledger values after the step, per fighter: `health`, `guard`, `exhaustion`, `tier`, `ko`, any resource id, any inflicted stack key (`chronos`), `condition`, `inState`, `state` (`dispersed` for a koByHits fighter). A claim on a resource that's draining untimed is a warning, not an error |
| `arena` | Arena values after the step, per section or wall |
| `arenaEvents[]` / `events[]` | Things no move produces: `crack`, `wall`, `ko` (with `reason`), `set` (values + `reason`), `exitState`, `tier`, `note`. `ko` and `set` are applied and reported as warnings |
| `note` | Free text, ignored |

**Rules decided 2026-12-19** (in `universal.json`):

| Field | Value | Meaning |
| --- | --- | --- |
| `recovery` | `maxHealthBetweenRounds` 50, `maxLimbBetweenRounds` 100 | Recovery between rounds is skill-based, so the amount is a round `sets` input. Going over the cap is a `REQUIREMENT_UNMET`. Limbs aren't modelled yet |
| `guardRegen` | `afterFrames` 60, `perSecond` 10 (provisional) | Guard regenerates after 60f without blocking, halved when Winded. Untimed until Phase 2 |
| `armour` | `damagePercent` 50, `recoverable` true (provisional) | Share of a hit's damage taken through armour |
| `multipleAttackers` | `"independent"` | No limit on attackers in startup; every attack resolves on its own frames |

A resource may set `blockedPercentOfHit` (a blocked move pays that % of its on-hit gain; Kronus 50) and `damageTakenPer` (+1 for every N health lost, remainder carried; Kronus gauge 3). A kit state may list `enhances` by input: `damagePercent` and `koAsConversion` (a hit counts as a conversion for hit-count KOs; Stormform's R1→d+2). `exhaustion.interrupted` is the cost of an attack that gets interrupted (0). A **move** may carry `advantage` (state moves: the actor's frame advantage once the move resolves, e.g. Rebound +20) and `estimate` (a note that its numbers are estimates, not Notion values).

## 3a. Space and movement

**Rules: `space`** (all provisional; tuned in Notion's *Space & Movement Baselines*). Universal numbers at rating 5. Distances are integer mm, speeds mm/frame, and fractions allow up to 4 decimals.

| Field | Default | Meaning |
| --- | --- | --- |
| `mmPerWidth`, `bodyRadius`, `clearance` | 800, 400, 400 | 1 width; body radius; lateral distance that clears a linear attack |
| `ratingBase`, `ratingPerPoint` | 50, 10 | multiplier % = base + perPoint × rating |
| `walkForward`, `walkBack`, `run`, `airDrift` | 30, 20, 100, 20 | top speeds (× multiplier) |
| `sidestepDistance`/`Speed`, `forwardDashDistance`/`Speed`, `backDashDistance`/`Speed` | 600/47, 1600/125, 1200/72 | burst moves: distance × m, peak speed × m². Baseline durations are 16f, 16f and 20f |
| `burstFrames` | 4 | **initial acceleration**: frames from rest to a burst move's peak (÷ m, fractional) |
| `accelerationFrames` | 30 | **sustained acceleration**: frames from rest to run speed (÷ m) |
| `lightExtension`, `heavyExtension`, `throwExtension`, `pushback` | 400, 600, 200, 400 | reach beyond body contact (× Range m); pushback (× Pushback m) |
| `spentDashPercent` | 75 | a Spent dash covers this % of the distance in the same time |
| `dashCancelPercent` | 0 | how far through a forward dash an attack can start. **Decided 2026-12-19: all movement cancels into movement or an attack at any frame (0)** |
| `arenaCross` | 20000 | distance for the "cross the arena" stat |

**Kit: `movement`.** `tiers` (optional) lists tier rewrites of the ratings, `[{ "minTier": 3, "ratings": { ... } }]`, applied in order when the fighter's tier is at least `minTier` (Zeus's Tier 3 Ἐλευθερία). `ratings` holds Notion lever points: `walk`, `forwardDash`, `backDash`, `sidestep`, `run`, `air` (0 = no air mobility), `burst`, `acceleration`, `range`, `pushback`. A missing lever is 5. `provisional` lists the ratings that are guesses. `overrides` sets absolute per-character values, which replace the derived ones (`walkForward`, `walkBack`, `run`, `airDrift`, `burstFrames`, `accelerationFrames`, `sidestepDistance`, `sidestepSpeed`, `forwardDashDistance`, `forwardDashSpeed`, `backDashDistance`, `backDashSpeed`, `lightExtension`, `heavyExtension`, `throwExtension`, `pushback`).

**Wall-splat range gate.** After a carry splats the target (`carry` in widths), the attacker must close the gap minus their fastest usable strike's reach extension, by walking or dashing (movement cancels at any frame), then hit within the wall-splat window. The ledger row says `in range` or `out of range` with the frames. Converting an out-of-range splat is a `WINDOW_MISS`. A check that used provisional numbers adds one `PROVISIONAL` warning.

**Map (`fixtures/maps/<id>.json`).** `cellSize` (mm), `origin` [x, y], `cols`, `rows`, `materials` (name → cracks to break layer 1), `defaultMaterial`, `strata` (cracks for layers 2, 3, …; default Fibonacci 2, 3, 5, 8, 13), `craterRadius` ([threshold ≤ N, radius in cells] pairs), `edge` (`circle` {x, y, r} or `polygon` [[x, y], …]), `walls` [{id, a, b}], `columns` [{id, x, y, r}], `cells` (per-cell `material`/`layer`/`cracks` overrides), `starts` (named start points, which must be inside the edge), and `sections` (a fight ledger's section name → its centre cell {col, row}). Maps are at most 38 m across.

A slam's floor impact is a **crack profile**: `cracks` added to every cell within `radius` cells of the landing cell. A cell at its threshold opens a crater sized by that threshold. Crater cells drop a layer with cracks reset, cracks past the threshold carry into the next layer, and the crater edge becomes lip walls. *(The fight validator still uses named `env.section`/`env.wall`; positions drive the grid from Phase 2.)*

## 3b. Run forward and the beat clock (Phase 2)

Claims never feed the computation: a fight with every claim removed (`claims`, `at`, `adv`, `startup`, `arena`, round-start claims, `final`) produces the same ledger. `fight-sim` (or `fight-validate --sim`) ignores claims and turns the clock on. `fight-validate --clock` checks claims against the timed ledger. With the clock off, output is unchanged from Phase 1.

**The clock.** Steps carry no frame timing, so each step's length is computed, and the next step starts that many frames later. Each JSON ledger row gets a `frame` (the frame the step starts on).

| Beat | Length |
| --- | --- |
| Attack | startup + `clock.activeFrames` + recovery. Recovery is the move's `recovery`, its `whiffRecovery` on a whiff, otherwise `clock.recovery.<kind>`. A Winded/Spent stage adds its recovery frames |
| Pending attack | Counted when it resolves: the resolving step takes the longer of its own length and the attack's |
| Movement token | `rules.movement.<token>.frames`: a number, or `forwardDash` / `backDash` / `sidestep` for the character's derived burst-move length (a Spent dash uses the Spent dash). Landing takes the last air move's `landing` |
| State or movement move (Sky Step, Rebound) | Its startup, or `clock.stateMoveFrames` if it has none |

Rest, regen and decay count from the **end** of the step that reset them. Each frame, in integers ("per second" rates add to an accumulator that pays a point per 60):

| Rule | Reset by | Effect |
| --- | --- | --- |
| Exhaustion rest | an attack, a block, a dash | after `exhaustion.restFrames`, −`restDrainPerSecond`/s |
| Guard regen | a block or Perfect Guard | after `guardRegen.afterFrames`, +`perSecond`/s, halved when Winded or worse. None under Wither |
| Resource decay | contact: a hit, block, Perfect Guard or absorb | `decay.amount` at `afterFrames` without contact, then every `everyFrames` |
| State drain | — | `drainPerSecond` while in the state. The state ends below `exitBelow` (or at 0) |
| Collapse | reaching 100 | `clock.collapse.frames` on one knee, then Exhaustion `returnsTo` |

Not timed yet: holding a stance (2%/s), Wither and Pinned, recoverable health from armour. Timed since §6a: Κενό (drain and 600f), the Citation (600f), dormant Burden (180f without a hit), Numb (120f) and Want clearing on refill.

## 3c. Multi-fighter (§6a, 2026-12-20)

**Fight.** `"advantage": "perPair"` stores advantage per (attacker, defender). `at` is checked against the step's `target` (or the only present opponent). `advVs` claims a pair: `{ "zeus": { "ponos": 5, "penia": null } }` (null = none). A hit changes only the two fighters' pair. A fighter with `start.present: false` isn't a default target until they act or are targeted.

**Step.** `fromBehind` puts the attack outside the defender's front arc, so it can't be blocked, Perfect Guarded or parried. `bodyBlock` on a resolving step (with `resolvesFor`) makes the actor take the pending attack instead (bodies block). Event `zoneTick` (`fighter`, `amount`) applies a zone's guard drain untimed. The clock ignores it and computes the drain itself. A third party can `interrupts` an attack aimed at someone else by hitting its attacker.

**Rules: `conditions`.** These come from the Conditions table. The engine knows each flag:

| Flag | Meaning |
| --- | --- |
| `countExcludes` | Not counted as conditions (Winded, Collapse). Spent counts. Dormant-type stacks with `countsAsCondition` count once |
| `doublesNext` | The next condition applied (stacks, Indicted, another condition) is doubled, then this one is spent (Want) |
| `placedOn: "deficit"` | Lands only if the target's special resource (else guard) is below full |
| `needsConditions` | Lands only on this many distinct conditions (Shame) |
| `disables` | Move kinds (`parry`), `perfectGuard`, or `limb` (a `Name:arms`/`Name:legs` variant: inputs ending in 1/2 or 3/4, throws excepted). A disabled input is a whiff (8%) and counts for the Citation |
| `clearsOnCleanHit`, `clearsWhenFull`, `clearsOnUse`, `clearsAtRoundEnd`, `frames` | When it clears (`frames` on the clock only) |
| `recoveryPerStack` | Indicted: + recovery on the indicted input (and advantage, if stage recovery affects advantage) |

**Kit.** `inflicts[]` gains `on: "hit"` with `inputs`, `dormant` (placed dormant; `activate:<key>` makes them active; only active stacks add startup), `clearsWhenSourceHit` (every stack is lost when the placer is hit while any is active), `dormantClearFrames` (clock) and `countsAsCondition`. Claims: `burden` (all stacks), `burdenActive`, `indicted` (all stacks). `whenHit.drain` (Στέρηση), `zones.<id>` (`frames`, `guardPercentPerSecond`, `widths`), `citation` (`frames`, `amount`, `doubledIfConditioned` = Σφάλμα), `noRest` (`exchanges`: Εξάντληση). Movement tokens with `moves: true` clear it.

**Move.** `drain` (`resource`, `guardPercent`, `doubledUnder`; on hit, after the hit's own state, so a drain to 0 guard breaks), `hitStateIfConditioned` (Error Compounded), `stackBonus` (`inflict`, `active`, `hitState`, `multiplier`; doesn't stack with a conversion's multiplier), `appliesOnHit` (`Numb:arms`). State moves with no hitbox take effects that act on their target: `activate:<key>`, `cite`, `apply:<condition>` and `zone:<id>`. One that finds nothing is a whiff.

Report rows add `advVs` (per-pair fights) and `marks` (Citation, zones, Indicted inputs, Εξάντληση, not yet present) only when they're non-empty, so older reports are byte-identical.

## 3d. Phase 3: fighters pick their own moves (2026-12-20)

**Engine as a session.** `Session` (validator.hpp) runs a fight one step at a time: `beginRound`, `step`, `endRound`, `finish`. `validateFight` is the same code in one call, and stepping any fixture gives a byte-identical report (tested). Reads for a policy: `view(id)` (the HUD snapshot plus airborne, bodiless, Collapse, the vulnerable state and its window, quick-rise, sidestep clear frame), `advOn(id, other)` and `options(id)` (moves usable right now, with modified startup and whiff recovery).

**Movement spends advantage (Jacob, 2026-12-20).** A movement token with `moves: true` shrinks advantage between the mover and their opponents by the frames it takes. It never flips the sign. Only the `adv` column of the pinned fights changed.

**1-D distance** (fight `"distance": <mm>`, opt-in; `fight-play` uses `rules.match.startDistance`, 2000 mm provisional). Each pair of opponents has a gap, centre-to-centre. Tokens with `travel: forward|back` change it: by `distance` if set, else by the dash's distance (`forwardDash`, `backDash`) or walk speed × frames. `lateral` leaves it. Contact adds the attacker's pushback. The gap never drops below two body radii. An attack whose reach is shorter than the gap can't connect (REQUIREMENT_UNMET). Reach comes from the move's `reach`, else the character's light (button 1), heavy (2, 3, 4) or throw reach. Rows show `distVs`.

**Clash** (`outcome: "clash"`, Jacob: Dragon Ball FighterZ). It resolves the opponent's pending attack when their landing frames are fewer than `clock.activeFrames` apart. Both cancel at 0/0, both pay `rules.clash.exhaustion` (4%, provisional), and they're pushed apart. Throws don't clash. A strike beats a throw that lands on the same frame.

**Throw break** (`outcome: "broken"`, `breakFrame`, `breakInput`; `rules.throwBreak`). Jacob: the break frame sets the advantage. `neutralFrame` (12) is 0/0; each frame earlier is +1 for the breaker, and each frame later is +1 for the thrower. The break must fall in `earliestFrame`–`latestFrame` (6–20, provisional; the floor stops mashing), and with `mustMatch` the button must be the throw's (`breakInput`, default its own buttons: `1+2`). Moves can be `unbreakable`. The thrower pays a block's Exhaustion.

**Oki** (`rules.oki`, Jacob: Tekken, not Street Fighter). A downed fighter can't be thrown. Only `groundHitInputs` (`d+`, provisional) or moves with `hitsGrounded` hit them. Wake-up tokens: `stay down` (`keepsDown`), `back roll` (opens the gap 1200 mm), `side roll` (lateral), `rise`, and `quick-rise`, which is soft KD only (an error after a hard KD).

**Profiles** (`fixtures/profiles/<kit>.json`, data, provisional):

| Key | Meaning |
| --- | --- |
| `neutral`, `plus`, `minus` | Intent weights by situation: `attack`, `throw`, `block`, `sidestep`, `parry`, `walk`. An intent with no usable move is dropped |
| `moves` | Input → weight when picking an attack, throw or parry. Missing = never |
| `punishRate`, `perfectGuardRate`, `quickRiseRate` | Percentages |
| `oki`, `okiAttack` | Wake-up weights (`stayDown`, `backRoll`, `sideRoll`, `rise`, `quickRise`) and pressure weights (`groundHit`, `meaty`, `throw`, `wait`) |
| `breakRate`, `breakRead`, `reactionFrames`, `reactionSpread` | Throw breaks |
| `backdash` (an intent) | Opens the gap |
| `adapt`, `readAfter` | Reads: how far (0–100, default 50, provisional) the intent mix moves toward the counter to what the opponent has chosen in that situation, ramping in over the first `readAfter` (20) choices seen. Intents the table weights 0 stay 0. The payoffs behind "counter" are a guess (`kPayoff` in `core/src/ai.cpp`); a guarding stance scores as a block |

**The exchange resolver** (`core/src/ai.cpp`). Each exchange is one of the following, in this order:

1. Collapse: the other fighter gets a free hit inside 90f.
2. A vulnerable state: the best-damage follow-up that fits the window (converting when the state allows), else the victim recovers.
3. A knockdown: oki, a two-sided guess. The downed fighter picks stay down, back roll, side roll, rise or quick-rise; the attacker picks a ground hit, a meaty, a throw or waiting. Stay down beats meaty and throw and loses to a ground hit; a side roll beats everything (every attack is linear); a back roll beats what no longer reaches; rising blocks strikes and loses to a throw.
4. A whiff: a punish inside the whiffer's active + recovery frames.
5. Block or hit advantage: a guaranteed punish when a move's startup is no slower than the advantage. Knockdown advantage never guarantees anything (it's a wake-up mix-up).
6. Otherwise both choose at once, among moves that reach (nothing reaches: close in with a walk or a dash). An attack lands at startup plus the frames its user is minus. The earlier landing wins; strikes whose active frames meet clash; on other ties a parry beats a strike and a strike beats a throw. Block stops strikes, not throws. A parry catches strikes only. A sidestep evades an attack landing after its clear frame (every attack is treated as linear). A back dash opens the gap before the attack lands. A throw on a fighter who isn't attacking (punishes included, except on a stagger or Collapse) can be broken: `breakRate`, `breakRead` (else a guess among 1, 2, 1+2), `reactionFrames` + 0..`reactionSpread`−1.

Each exchange becomes ordinary steps, so the engine checks every AI fight. RNG: PCG32 in the core, seeded per fight.

**`rules.match.roundFrames`**: the round's time limit (3600f, provisional). At time-out, the higher share of health wins.

**CLI:** `fight-play --matchup zeus:1 bia:2 --seed 42 [--json] [--no-ledger] [--emit out.json] [--frames N]`. `--emit` writes the AI's steps as a fight file. `fight-sim` replays it to the same ledger.

### Spacing (2026-12-28, optional)

| Profile key | Meaning |
| --- | --- |
| `outranged` | Replaces `neutral` while they can hit me and I can't hit them |
| `outranging` | Replaces `neutral` while I can hit them and they can't hit me |
| `reactRate` | % of slow strikes answered on sight: a sidestep if there's time to react and clear it, else a block if walking. Also dashes in on a whiff too far away to punish |

Range is the longest strike each fighter would use. No profile sets these yet, so nothing changes by default. `fight-batch --spacing N` turns them on for both fighters with reaction rate N.

## 3e. Phase 4: batch balance runs (2026-12-21)

**No-report path.** `RunOptions.ledger` (and `PlayOptions.ledger`) defaults to `true`. When it's `false`, each round keeps only its latest row, which is the one `Session::step` returns. Issues, start and final snapshots and the arena are still collected, so a fight ends exactly as it does with the ledger on (tested).

**`runBatch`** (`core/include/unbounded/batch.hpp`) plays seeds `firstSeed … firstSeed + count − 1` with the ledger off and returns integer totals: fights, draws, stalled, illegal fights and their seeds, frames (sum, min, max), steps, and per fighter wins (KO and time-out), health left on a win, damage dealt (in all and by move) and input counts. It also sums the provisional AI defaults hit. `merge` adds split ranges, and merged in seed order the result is identical to one run, key order included.

**CLI:** `fight-batch --matchup zeus:1 bia:2 [--seeds 1000] [--first 1] [--threads N] [--frames N] [--set <path>=<v> …] [--sweep <path>=<a>,<b>,…] [--json] [--root <repo>]`. Threads take contiguous seed ranges, so the totals don't depend on the thread count. Text output adds a 95% Wilson interval on each win rate and the run's speed. `--json` carries no timing. Exit code 1 if any fight had an illegal AI step or stalled.

**Damage by move.** `PlayResult.damage` (fighter → input → `{damage, hits}`) records the opponent health each of a fighter's inputs took: the AI reads both fighters' health before and after every step, and health lost counts to the step's input (throws, and wall or floor damage on that step, included). Health lost on the loser's own step would count under `"(own step)"`. The per-input damage adds up to `damageDealt` (tested). `FighterTally.damageBy` sums it over a batch, and `fight-batch --json` gives it per fighter as `damageBy`, sorted by damage. The text output adds a table per fighter: share of the damage, hits, damage per hit, uses and hit rate (hits ÷ uses).

**Sweeps.** `--set <path>=<value>` changes one value before the matchup loads (repeatable). `--sweep <path>=<a>,<b>,…` plays the whole batch once per value and prints the win rates side by side (`--json`: `sweep.points[]`, each with its `value` and the same totals as a single run). Paths are dotted:

| Path | Changes |
| --- | --- |
| `<fighter>.profile.<key…>` | that fighter's AI profile (`bia.profile.neutral.walk=30`, `zeus.profile.moves.d+2=5`) |
| `<fighter>.kit.<key…>`, `<fighter>.movement.<key…>` | that fighter's kit (`bia.movement.ratings.sidestep=5`) |
| `rules.<key…>` | the universal rules (`rules.exhaustion.blocked=4`) |

Every key but the last must exist; the last may be new. Values are JSON if they parse (`30`, `true`, `[1,2]`), else strings. Mirror matches name the second fighter `<kit>2`. `--set` values show in the JSON as `set`.

Still 1v1 only, like `play`.

## 3f. Archetype testing (2026-12-21)

A kit whose tools fit its archetype should win most when it's played as that archetype. Archetype testing plays every kit as every archetype and checks.

**Kit:** `archetypes` (optional) lists the intended playstyle archetypes from Notion's System Archetype Context, primary first, as profile names: `"archetypes": ["whiff-punisher", "fundamentalist"]`. A move may set `roles` to say what it's for. Without `roles`, its roles are derived (`deriveRoles`):

| Role | Derived when |
| --- | --- |
| `throw`, `parry` | its kind (no other roles) |
| `poke` / `heavy` | startup ≤ 12 / ≥ 16 |
| `launcher` / `knockdown` / `setup` | hit state launch or groundBounce / hardKD or softKD / crumple, stagger or latch |
| `plus` / `safe` / `unsafe` | on block > 0 / ≥ −2 / ≤ −10 |
| `long` | reach ≥ 1500 mm |

**Archetype profiles** (`fixtures/profiles/archetypes/<name>.json`) are ordinary profiles that weight `roles` (role → weight) instead of inputs, so they play any kit. A move named in `moves` keeps its own weight. Any other move weighs the sum of its roles' weights. Profiles: `brawler`, `grappler`, `zoner`, `trickster`, `fundamentalist`, `whiff-punisher` (Notion's opponent-archetype list, plus Bia's Momentum Brawler), and `baseline`, the control opponent. All numbers are provisional.

**Matchups:** `kit:tier@archetype` plays a kit with an archetype profile, in `fight-play` and `fight-batch` as well (`fight-batch --matchup bia:2@brawler zeus:1@baseline`).

**Roster:** `fixtures/roster.json` lists the kits ready for archetype runs and the tier each is tested at.

**CLI:** `fight-archetypes [--roster fixtures/roster.json] [--kits zeus:1 …] [--archetypes a …] [--opponent baseline] [--seeds 1000] [--first 1] [--threads N] [--detail] [--json] [--root <repo>]`. For each roster kit and each archetype it plays every other roster kit, which stays on the `--opponent` profile, and pools the win rate. It prints two tables:

1. **Profile fit.** Each kit's win rate as each archetype. FITS if its primary archetype is best. "fits (within noise)" if the 95% intervals of the primary and the best overlap. MISS otherwise.
2. **Kit fit.** For each archetype, the kits ranked. The kit built for it should top the column.

`--detail` adds each kit's results by opponent. Exit code 1 if any fight had an illegal AI step or stalled.

### Simulator gaps closed (2026-12-21)

| What | Where | How it works |
| --- | --- | --- |
| **Armour (Power Crush)** | move `armour: [first, last]` | Frames of the move's own startup (1 = its first frame). The AI resolves it: a faster strike landing inside the slower strike's armour is `absorbed` (its damage goes through at `rules.armour.damagePercent`, its hit state doesn't, and there's no pushback), then the armoured move lands. A throw beats armour. If the absorbed hit kills, the armoured move is gone |
| **Evasion** | move `evasive: [first, last]` | A faster strike landing in those frames whiffs, and the evasive move lands |
| **Tracking** | move `tracks: true/false`; rules `tracking.roles` | A tracking move isn't evaded by a sidestep. Unset on the move, any of its roles listed in `tracking.roles` makes it track. The default is `[]`: no move grid marks tracking yet |
| **Back dash timing** | — | A back dash clears an attack once it has covered the distance to the edge of the attack's reach (`frameToCover`). An attack landing sooner catches the fighter mid-dash. Before, the whole dash happened first |
| **Stances** | kit `states.<id>`: `maxFrames`, `endsOnMovement`, `endsOnHitStates`, `reflectGuardOnBlock`, `guarding`, `exhaustionPerSecond` | Leonidas's Hold uses all of them: 90f, ends on movement or launch, a blocked strike returns its guard damage to the attacker, he guards in it, and it costs 2%/s Exhaustion on the clock. Holding a stance counts as effort, so there's no Exhaustion rest during it |
| **Stance choices** | profile intent `stance`; profile table `inStance` | `stance` weights entering any stance the kit can enter now (`Session::stances`). In a guarding stance, `inStance` replaces the situation tables. A strike landing before the entry's startup ends hits; later, it meets the stance. Throws beat it |
| **Settled clock** | `Session::settle()` | The AI applies the time the last step took before it reads the state, so it doesn't choose from a stale view (a Seal that has just run out, Exhaustion that has just ticked). The notes still go on the next step's row |

## 3g. Parries (Jacob, 2026-12-21)

A parry catches a **strike** (never a throw) that **reaches the parrier**. A strike that falls short leaves nothing to catch: both whiff, and whoever is still recovering can be punished for the difference. That's usually the parrier, since parries have long whiffs. The parry wins even when the strike reaches farther than the parry does.

| Move field | Meaning |
| --- | --- |
| `catchWindow` (parry) | Frames the parry is active, from its startup. Unset: `rules.parry.catchWindow` (3, provisional) |
| `catchRange` (parry) | Only strikes thrown from this close (mm, centre to centre) are caught. **Unset: any strike that reaches** (Jacob, the default). A Yoshimitsu-style flash parry gets a small one |
| `catches: { limb: [...], height: [...] }` (parry) | Only strikes with these tags are caught. Unset: everything |
| `limb` (any strike) | `punch`, `kick`, or anything else the grid uses |
| `height` (any strike) | `high`, `mid` or `low` |

An untagged strike against a filtered parry is caught, with a RULE_UNDEFINED warning, until the Move Grids tag their moves.

**Timing.** A written parry is timed: the parrier presses it so the window meets the strike. The engine only rejects a parry that can't be up before the strike lands (startup, plus the frames the parrier is minus). The window binds the AI, which commits before it knows what's coming:

- **Blind:** the window opens at the parry's landing frame, and a strike landing after it closes isn't caught. The parry whiffs and the strike hits.
- **Reacted:** a strike landing at least the parrier's reaction time (`reactionFrames` + 0..`reactionSpread`−1, as for throw breaks) after the parry could be up can be timed, and is caught. Slow heavies are easy to parry; fast pokes need a guess.

Parries that miss on the window, range or filter count in the provisional list (`ai.parry: …`).

## 3h. Teleport, dash-cancel and dodge crumple (Hermes, 2026-12-28)

All opt-in kit data. A kit without these fields plays exactly as before.

| Field | Where | Meaning |
| --- | --- | --- |
| `teleport` | a `movement` move with a numeric `startup` | `gone`, `arrival`, `arrivalRead` (frames), `distance` (mm), `behindWithin` (mm; unset = it moves away), `exhaustion`. Grounded only |
| `onContact` | strike | `forward` (mm) and `exhaustion`, applied on hit, block or Perfect Guard, never on whiff. The cancelled variant is its own input (`1~dash`), and its `onBlock`/`onHit` already include the cancel |
| `hitStateIfEvaded` | strike with `evasive` | The hit state if those frames dodged an attack; otherwise `onHit` |
| `endsBehind` | any attack | Noted in the ledger on hit |

**Writing a teleport.** To go through an attack, the attacker's step has no outcome, and the teleport resolves it:

```json
{ "n": 1, "actor": "zeus", "input": "f+2" },
{ "n": 2, "actor": "hermes", "input": "f+R1", "resolves": "whiff" },
{ "n": 3, "actor": "hermes", "input": "f+2", "at": 30, "outcome": "hit" }
```

A written teleport is timed for the read by default. `delay` (frames after he could first act) fixes the start instead. If the attack lands during the startup, the step is illegal. If it lands after the gone frames, it whiffs (every attack is linear) but isn't a read. The advantage left is the frames the attacker still has to recover once he can act. With nothing to evade, a teleport after the opponent's whiff is also a read.

**AI.** Intent `teleport` (the `moves` table weights which one). It's chosen at the same moment as the other fighter's move: a strike landing in the startup hits it, one landing later whiffs, and one slower than reaction time + startup is timed for the read. A waiting fighter punishes the arrival if they react in time. A punish that nothing else reaches can use a teleport first (`f+R1, f+2`).

## 3i. MES: Move Effectiveness Score (2026-12-28)

`fight-mes [<kit>:<tier> …] [--roster fixtures/roster.json] [--json] [--root <repo>]` scores every move a kit has at a tier. It prints Markdown for a character's MES Evaluation page. `fight-batch` shows the same score next to each move's simulated damage (text output only, so `--json` totals don't change). The engine and the AI never read it.

The base is Notion's Move List Creation Guide (Step 4). Startup, recovery and frame advantage were reweighted from simulated fights (RETURN.md).

| Part | Formula | From the kit |
| --- | --- | --- |
| Startup | 2.25 · (30 − frames) | `startup` |
| Active | 5 · ln(1 + frames) | `rules.clock.activeFrames`; `catchWindow` for a parry |
| Recovery | 0.13 · (40 − frames) | `whiffRecovery`, else `recovery`, else `landing`, else the clock default |
| Block, hit | 0.14 · `onBlock`, 0.07 · `onHit` | Strikes. A move with a hit state scores under propulsion, not hit |
| Range | 10 · ln(1 + widths) | the move's reach at that tier |
| Propulsion | 8 · ln(1 + widths) | a value per hit state, else the character's pushback; plus `carry` |
| Damage | 6 · √damage | `damage` (base value; resource bonuses aren't counted) |
| Guard | 0.5 · guard damage | `guardDamage` |
| Mechanic | 2 · pips | `onHitGain`, else the resource's `hit` event |
| Counter-hit | the extra propulsion of `counterHitState` × skill | |
| Effects | a value each | `armour`, `wall`, `evasive`, `drain`, `appliesOnHit`, `inflicts`, crumple, stagger |

A move's MES is the sum. Every weight and provisional value is in `fixtures/rules/mes.json`.

- The average covers strikes and throws. Parries are scored but left out. Stances, movement and respawns aren't scored.
- An outlier is 1.5 standard deviations from its own kit's average.
- Kit values a formula wanted and didn't get are named in the Notes column and score 0. Default recovery is counted under the table.
- Limb damage, punish bonuses and side/back-hit bonuses are in the guide but not in the kits.

**Band and complexity (Jacob, 2026-12-28).** A kit's average should sit within ±5 of the other roster kits at the same tier. A more complex kit may be stronger: each system past three raises its ceiling by 2, up to 10. Systems are counted from the kit at that tier: resources, stances, zones, inflicts, conditions, Citation, passives, Mimesis, teleport, dash-cancel, Sky Step. Respawn doesn't count.

**Kit:** `systems` (optional) declares what those fields can't show, with the tier each arrives at: `"systems": [{ "name": "seasons", "tier": 1 }]`. Demeter uses it.

A variant the engine can never pick at a tier (same input and requirements as an earlier move) isn't scored. Seed bonuses, like other resource bonuses, aren't either.

## 3j. Seasons and seeds (Demeter, 2026-12-28)

Tiers 0–6 only, as on her approved Move Grid.

**Kit: `cycle`.** `seasons[]` (`id` = one of the kit's `states`, `minTier`, `burst`), `guardCost`, `exhaustion`, `seeds` (`cap`, `armFrames`, `floorFrames`, `bodyFrames`, `dormantIn`, `persistTier`). A match starts in the first season. A `burst` has `damage` and `guardDamage` (thorns), or `heal` and `guardHeal` (bloom, no allegiance check).

**Moves.** Effects: `turnSeason`, `plantSeed`. Hit effects: `floorSeed`, `bodySeed`, `lastingSeed` (a body seed that survives a season turn), `pin`, `burstBodySeeds`. Flags: `downedOnly`, `behindOnly`, `seedBonus`, `witheredBonus`.

**States** gain `blocksFree` (Hold). **Steps** gain `wait` (frames, clock only) and the event `stepOnSeed`. **Claims** gain `seeds` and `pinned`.

**Seed fuse.** `cycle.seeds.fuseFrames` (default 0) is the time between a floor seed being set off (stepped on, or a season turn with someone on it) and it bursting. A step whose fighter is clear of the seed within the fuse uses it up harmlessly. How fast a fighter gets clear comes from their movement ratings.

**Stagger.** A strike on a staggered fighter ragdolls them: into the wall if the step has one (`env.wall`), otherwise the move's own knockdown or launch, otherwise soft KD. Damage is normal, not a conversion. A grab still lands as a grab.

**Presses** (`rules.presses`, Jacob 2026-12-28; numbers provisional). Step flags on the attack that lands:

- `hitPress`: the target pressed on the exact frame the strike landed and gets `hitPressPercent` (25) of its damage back, rounded down. Any strike on anyone, but it can't save them from a killing blow.
- `mash` (count): the frames on which a staggered target pressed something. Each takes `mashFrames` (2) off the window. Several buttons on one frame count once.
- Once they're out, strikes can be blocked. A grab still lands unless they had time to sidestep clear or land a jab first, and they can break it.
- `overpress`: still pressing as they recover. An attack comes out, so they can't block or break, and the follow-up has the full window.
- `timedBlock`: a staggered target blocked on the exact frame. Strikes only. A masher can't also use this or `hitPress`.

Profiles: `timedPressRate` (default 10%), `mashRate` (100%), `mashGap` (frames between presses, 4) and `overpressRate` (25%).

**Arena edge.** Fight `arenaLength` (mm, set from `rules.match.arenaLength` in AI matchups; needs `distance` and two fighters) gives each fighter the floor behind them. Back dashes, walks and pushback stop at the edge. A teleport behind swaps the two sides.

**`rules.states.<name>.followUpFrames`** (optional, unset): frames of the window left once the attacker has recovered. At 20 for `launch` it catches a 28f follow-up; every other fight in `fixtures/fights` still gives the same result.

Not modelled: positions (any grounded move by the fighter a seed was planted under finds it; Θερισμός's arc covers every seed), low profile, Cycle Step's sides. The movement token `fall` ends an unconverted launch: the fighter is downed (soft KD).

## 4. Report

`node src/cli.ts <fight.json>` prints, and `--json` returns:

- `pass` — true if there are no errors
- `errors[]` and `warnings[]` — `code`, `round`, `roundName`, `step`, `actor`, `input`, `message`
- `rounds[].rows[]` — one ledger row per step: every fighter's health, guard, Exhaustion, resources, layer, conditions, state and advantage, plus the arena
- `final`, `arena`

| Code | Severity | Raised when |
| --- | --- | --- |
| `UNKNOWN_MOVE` | error | The input isn't a movement token or a kit move |
| `RESOURCE_BELOW_COST` | error | A move's `cost` is more than the fighter has |
| `REQUIREMENT_UNMET` | error | Tier too low, a `requires` fails, a second Sky Step, a throw guarded, a conversion claimed on a non-convertible state, an impossible interrupt, acting while KO'd or Collapsed |
| `ARENA_CONTRADICTION` | error | A section or wall doesn't exist or is already spent, or an arena claim is wrong |
| `FRAME_MISMATCH` | error | Claimed startup ≠ kit startup plus stage modifiers |
| `ADVANTAGE_MISMATCH` | error | An `at` or `adv` claim ≠ computed advantage |
| `LEDGER_MISMATCH` | error | A health, guard, Exhaustion, resource, condition or state claim is wrong |
| `WINDOW_MISS` | error | The follow-up's startup doesn't fit the vulnerable state's window |
| `UNRESOLVED_ATTACK` | warning / error | An attack never gets an outcome, or a step resolves one that doesn't exist |
| `RULE_UNDEFINED` | warning | The rules don't define what's needed (null damage, armour damage, etc.) |
| `UNTIMED` | warning | A time-based rule (decay, rest) can't be checked because steps have no timing |
| `PROVISIONAL` | warning | A check was computed, but with provisional numbers (listed separately in Markdown reports) |
