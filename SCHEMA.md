# Schema

Three JSON files go into a validation: **universal rules**, one **kit** per fighter, and the **fight**. All are `schemaVersion: 1`. TypeScript definitions are in `src/types.ts`; this file is the readable version.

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
| `movement.<token>` | Inputs that aren't kit moves: `walk in`, `dash`, `guard`, `quick-rise`, `—` and so on. `exhaustion: "dash"` charges the dash cost; `guarding` marks a hold |

## 2. Kit (`fixtures/kits/<id>.json`)

One per character, from that character's **Move Grid** page.

| Field | Meaning |
| --- | --- |
| `id`, `character` | Fight files refer to the `id` |
| `status` | `from-notion`, `DRAFT` or `test` |
| `source` | Notion page title, URL, last edit |
| `health.max`, `guard.max` | Usually 100 |
| `resources.<id>` | Character resources (Bia's `momentum`): `min`, `max` (`null` = uncapped), `start`, `events` (change on `hit` / `absorb` / `blocked` / `perfectGuarded` **by this fighter's attacks**), `decay`, `resetsAtRoundStart` |
| `layers[]` | Threshold unlocks: `level`, `resource`, `threshold`, `minTier`, `damageBonus` (0.08 = +8%), `armourRemovedFrom` |
| `respawn` | `minTier`, the `input`, and what it `restores` |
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
| `requires[]` | `{type:"airborne"}`, `{type:"bodiless"}`, `{type:"afterHit", input}`, `{type:"afterPerfectGuard"}`, `{type:"minResource", resource, amount}` |
| `cost` | `{ resourceId: amount }`, deducted on use |
| `effects[]` | `enterAir` (one per airborne sequence), `land`, `resetAirLimit`, `respawn` |
| `hitEffects[]` | `rebound`: on hit, stays airborne and unlocks `Rebound` |
| `provisional[]` | Which fields are provisional numbers |

## 3. Fight (`fixtures/fights/<id>.json`)

One per Fight Ledger row, from its beat tables.

| Field | Meaning |
| --- | --- |
| `id`, `title`, `no`, `status`, `source` | `no` is the Fight Ledger No. |
| `rules` | Path to the rules file (relative to the fight file) or inline |
| `roundMode` | `phases` = the rounds are beats of one continuous encounter (nothing resets, as in the Notion tables). `rounds` = game rounds (`resetsAtRoundStart` resources reset) |
| `fighters[]` | `id`, `kit` (path or inline), `tier`, `start` (`health`, `guard`, `exhaustion`, `resources`, `conditions`) |
| `arena` | `strata[]` (`layer`, `crackLimit`), `sections` (`layer`, `cracks`, `state`), `walls` (`intact` / `marked` / `broken`). A section that craters drops a layer, resets cracks, and creates the wall `<section>-lip` |
| `rounds[]` | `name`, optional start `claims` and `arena` claims, `steps[]`, optional `end` text |
| `final` | Claims checked after the last step |

### Step

| Field | Meaning |
| --- | --- |
| `n` | Beat number from the table |
| `actor` | Fighter id. `target` if there are more than two fighters |
| `input` | One or more tokens, comma-separated, in order: `"dash, f+3"`, `"rise, dash"`. Each token is a `movement` key or a kit move |
| `startup` | The table's **Frames** column. Compared with kit startup plus stage modifiers |
| `at` | The actor's frame advantage when the step starts ("At +8") |
| `outcome` | Outcome of this step's attack: `hit`, `block`, `perfect-guard`, `whiff`, `absorbed` |
| `resolves` | On the **defender's** step: the outcome of the opponent's still-pending attack (an attack with no `outcome` stays pending until the next step) |
| `interrupts` | The actor's attack beats the pending attack. Timing is checked |
| `conversion` | Asserts the hit is a conversion (optional; conversions apply automatically on convertible states) |
| `counterHit` | Uses `counterHitState` |
| `env` | `section` (floor for a ground bounce), `wall` (wall for a splat), `terminal` (state to use when the kit has none, or after a conversion) |
| `adv` | Frame advantage after the step, per fighter ("B −3") |
| `claims` | Ledger values after the step, per fighter: `health`, `guard`, `exhaustion`, any resource id, `condition`, `state` |
| `arena` | Arena values after the step, per section or wall |
| `arenaEvents[]` | Manual arena changes (`crack` a section, set a wall's state) |
| `note` | Free text, ignored |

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
| `RULE_UNDEFINED` | warning | The rules don't define what's needed (null damage, carry range, etc.) |
| `UNTIMED` | warning | A time-based rule (decay, rest) can't be checked because steps have no timing |
