# Zeus vs. Bia (the hold)

Fight Ledger No. 6 · Outcome: Stall / Delay · [Notion](https://app.notion.com/p/3d90596e1aaa81258b40c6e642618302) · Checked 2026-12-19

> **❌ Not legal yet: 17 beats break the rules.** Ledger claims (health, guard, Exhaustion, resources, stacks) (30); Startup and landing frames (2).
> Everything else checks out, including arena state (sections, cracks, walls).

| Check | Result |
| --- | --- |
| Every input exists in the kit | ✅ |
| Tier, requirements, Sky Step limit, throws, interrupts, KOs | ✅ |
| Resource costs | ✅ |
| Arena state (sections, cracks, walls) | ✅ |
| Startup and landing frames | ❌ 2 |
| Frame advantage | ✅ |
| Ledger claims (health, guard, Exhaustion, resources, stacks) | ❌ 30 |
| Follow-ups fit their windows | ✅ |
| Every attack resolves | ✅ |

## Problems

| Beat | Phase | Problem |
| --- | --- | --- |
| #11 Bia `dash, f+3` | The Floor | Step 11: Zeus guard claimed 59, computed 78 |
| #11 Bia `dash, f+3` | The Floor | Step 11: Bia exhaustion claimed 23, computed 19 |
| #13 Bia `dash, f+3` | The Floor | Step 13: Bia exhaustion claimed 30, computed 26 |
| #14 Bia `f+3` | The Floor | Step 14: Zeus guard claimed 41, computed 60 |
| #14 Bia `f+3` | The Floor | Step 14: Bia exhaustion claimed 34, computed 30 |
| #15 Bia `f+3` | The Floor | Step 15: Zeus guard claimed 23, computed 42 |
| #15 Bia `f+3` | The Floor | Step 15: Bia exhaustion claimed 38, computed 34 |
| #16 Bia `dash, f+3` | The Floor | Step 16: Bia exhaustion claimed 41, computed 37 |
| #17 Zeus `R1` | The Floor | Step 17: Bia exhaustion claimed 49, computed 45 |
| The Pit | The Pit | Round start: Zeus guard claimed 23, computed 47 |
| The Pit | The Pit | Round start: Bia exhaustion claimed 49, computed 44 |
| #20 Bia `rise, dash` | The Pit | Step 20: Bia exhaustion claimed 52, computed 43 |
| #20 Bia `rise, dash` | The Pit | Step 20: Bia should be Winded; computed conditions: none |
| #21 Bia `f+2` | The Pit | Step 21: Bia exhaustion claimed 60, computed 51 |
| #23 Bia `1` | The Pit | Step 23: Zeus guard claimed 19, computed 60 |
| #23 Bia `1` | The Pit | Step 23: Bia exhaustion claimed 64, computed 55 |
| #24 Bia `R1` | The Pit | Step 24: Bia exhaustion claimed 68, computed 59 |
| #27 Bia `u+2` | The Pit | Step 27: Bia exhaustion claimed 76, computed 67 |
| #27 Bia `u+2` | The Pit | Step 27: Bia should be Spent; computed conditions: Winded |
| #28 Bia `f+1` | The Pit | f+1: claimed 14f startup, computed 12f |
| #28 Bia `f+1` | The Pit | Step 28: Zeus guard claimed 13, computed 54 |
| #28 Bia `f+1` | The Pit | Step 28: Bia exhaustion claimed 80, computed 71 |
| #29 Bia `f+3` | The Pit | f+3: claimed 18f startup, computed 16f |
| #29 Bia `f+3` | The Pit | Step 29: Zeus guard claimed 50, computed 36 |
| #29 Bia `f+3` | The Pit | Step 29: Zeus state claimed stagger, computed null |
| #29 Bia `f+3` | The Pit | Step 29: Bia exhaustion claimed 84, computed 75 |
| #31 Bia `1` | The Pit | Step 31: Zeus guard claimed 46, computed 32 |
| #31 Bia `1` | The Pit | Step 31: Bia exhaustion claimed 88, computed 79 |
| #34 Bia `dash` | The Pit | Step 34: Bia exhaustion claimed 91, computed 82 |
| #37 Zeus `guard` | The Pit | Step 37: Bia exhaustion claimed 95, computed 86 |
| final | final | Final: Zeus guard claimed 46, computed 36 |
| final | final | Final: Bia exhaustion claimed 95, computed 86 |

## Provisional numbers

Checked, but with numbers that are still placeholders. Tune them in Notion.

- **Whole fight**: Clock on. Steps carry no timing, so beat lengths are provisional defaults: attacks take startup + 2f active + recovery (strike 16f, throw 24f, parry 20f, or the kit's own), movement tokens take rules.movement frames, dashes and sidesteps use each character's derived length.
- **Whole fight**: Guard regen is provisional: 60f without blocking, then +10/s, halved when Winded.
- **#33 Bia `1+2`**: Wall-splat reach after a carry is computed from provisional movement numbers (Space & Movement Baselines).

## Start → end

| Fighter | Start | End |
| --- | --- | --- |
| Zeus | Tier 1 · 36 HP · 95 guard · 0 Exh | Tier 1 · 8 HP · 36 guard · 0 Exh |
| Bia | Tier 2 · 100 HP · 100 guard · 0 Exh · M 1 | Tier 2 · 14 HP · 100 guard · 86 Exh · M 1 · Spent |

Arena at the end: Section A: crater, layer-2 floor at 0/2 cracks · Wall A-lip: used once (next splat breaks it)

## Beat by beat

Bold = changed on that beat. ❌ = a problem listed above.

### 1 · Contact

Start: Zeus: Tier 1 · 36 HP · 95 guard · 0 Exh · Bia: Tier 2 · 100 HP · 100 guard · 0 Exh · M 1  
Arena: Section A: layer 1, 2/3 cracks

| # | Who | Input | Result | Zeus<br><sub>HP · Guard · Exh</sub> | Bia<br><sub>HP · Guard · Exh</sub> | Note |
| --- | --- | --- | --- | --- | --- | --- |
| 1 | Bia | `walk in` | — | 36 · 95 · 0 | 100 · 100 · 0 · M 1 |  |
| 2 | Bia | `f+1` | Blocked | 36 · **89** · 0 | 100 · 100 · **4** · M 1 |  |
| 3 | Zeus | `1` | Hits for 5 | 36 · 89 · 0 | **95** · 100 · 4 · M 1 |  |
| 4 | Bia | `2` | Blocked | 36 · **77** · 0 | 95 · 100 · **8** · M 1 | Zeus doesn't press: a jab would be absorbed |
| 5 | Zeus | `1+2` | Hits for 22 → soft knockdown | 36 · 77 · 0 | **73** · 100 · 8 · M 1 _downed_ | Armour absorbs strikes, not hands |
| 6 | Bia | `quick-rise` | — | 36 · 77 · 0 | 73 · 100 · 8 · M 1 |  |
| 7 | Bia | `R1` | Whiffs | 36 · 77 · 0 | 73 · 100 · **16** · M 1 | Zeus sidesteps |
| 8 | Zeus | `u+2` | After 32f: Zeus guard +4; hits for 13 → crumple | 36 · **81** · 0 | **60** · 100 · 16 · M 1 _crumple_ | Whiff punish. Crumple |
| 9 | Zeus | `2` | After 33f: Zeus guard +6; hits for 27 (conversion ×2.25 on crumple) → soft knockdown | 36 · **87** · 0 | **33** · 100 · 16 · M 1 _downed_ |  |

### 2 · The Floor

Start: Zeus: Tier 1 · 36 HP · 87 guard · 0 Exh · Bia: Tier 2 · 33 HP · 100 guard · 16 Exh · M 1  
Arena: Section A: layer 1, 2/3 cracks

| # | Who | Input | Result | Zeus<br><sub>HP · Guard · Exh</sub> | Bia<br><sub>HP · Guard · Exh</sub> | Note |
| --- | --- | --- | --- | --- | --- | --- |
| 10 | Bia | `quick-rise` | After 34f: Zeus guard +6; Bia Exhaustion −1 | 36 · **93** · 0 | 33 · 100 · **15** · M 1 |  |
| ❌ 11 | Bia | `dash, f+3` | After 20f: Zeus guard +3; Bia Exhaustion −3; blocked | 36 · **78** · 0 | 33 · 100 · **19** · M 1 |  |
| 12 | Zeus | `walk back` | — | 36 · 78 · 0 | 33 · 100 · 19 · M 1 | Doesn't take the +6 throw |
| ❌ 13 | Bia | `dash, f+3` | Perfect Guarded | 36 · 78 · 0 | 33 · 100 · **26** · M **0** |  |
| ❌ 14 | Bia | `f+3` | Blocked | 36 · **60** · 0 | 33 · 100 · **30** · M 0 |  |
| ❌ 15 | Bia | `f+3` | Blocked | 36 · **42** · 0 | 33 · 100 · **34** · M 0 |  |
| ❌ 16 | Bia | `dash, f+3` | Pending (16f), resolved later | 36 · 42 · 0 | 33 · 100 · **37** · M 0 |  |
| ❌ 17 | Zeus | `R1` | Sky Step; Bia's f+3 whiffs | 36 · 42 · 0 | 33 · 100 · **45** · M 0 | Sky Step. The palm passes under him |
| 18 | Zeus | `R1→f+2` | Hits for 14; section A craters → ground bounce; Rebound available | 36 · 42 · 0 | **19** · 100 · 45 · M 0 _ground bounce_ | Crack 3 of 3. The crater opens |
| 19 | Zeus | `Rebound` | After 37f: Zeus guard +5; Bia Exhaustion −1 | 36 · **47** · 0 | 19 · 100 · **44** · M 0 _ground bounce_ | Takes neither the conversion nor the exit. Drops into the pit |

Arena after: Section A: crater, layer-2 floor at 0/2 cracks · Wall A-lip: intact

### 3 · The Pit

Start: Zeus: Tier 1 · 36 HP · 47 guard · 0 Exh · Bia: Tier 2 · 19 HP · 100 guard · 44 Exh · M 0  
Arena: Section A: crater, layer-2 floor at 0/2 cracks · Wall A-lip: intact

| # | Who | Input | Result | Zeus<br><sub>HP · Guard · Exh</sub> | Bia<br><sub>HP · Guard · Exh</sub> | Note |
| --- | --- | --- | --- | --- | --- | --- |
| ❌ 20 | Bia | `rise, dash` | After 20f: Zeus guard +3; Bia Exhaustion −4 | 36 · **50** · 0 | 19 · 100 · **43** · M 0 |  |
| ❌ 21 | Bia | `f+2` | After 49f: Zeus guard +8; whiffs | 36 · **58** · 0 | 19 · 100 · **51** · M 0 _now Winded_ | Zeus sidesteps |
| 22 | Zeus | — | After 36f: Zeus guard +6 | 36 · **64** · 0 | 19 · 100 · 51 · M 0 | Doesn't punish |
| ❌ 23 | Bia | `1` | Blocked | 36 · **60** · 0 | 19 · 100 · **55** · M 0 |  |
| ❌ 24 | Bia | `R1` | Perfect Guarded | 36 · 60 · 0 | 19 · 100 · **59** · M 0 |  |
| 25 | Bia | `1+2` | Pending (12f), resolved later | 36 · 60 · 0 | 19 · 100 · 59 · M 0 |  |
| 26 | Zeus | `1` | Interrupts Bia's 1+2; hits for 5 | 36 · 60 · 0 | **14** · 100 · 59 · M 0 |  |
| ❌ 27 | Bia | `u+2` | Whiffs | 36 · 60 · 0 | 14 · 100 · **67** · M 0 | Sidestep |
| ❌ 28 | Bia | `f+1` | Blocked | 36 · **54** · 0 | 14 · 100 · **71** · M 0 |  |
| ❌ 29 | Bia | `f+3` | Blocked | 36 · **36** · 0 | 14 · 100 · **75** · M 0 _now Spent_ | Guard break → stagger |
| 30 | Bia | `u+1` | Hits for 8 | **28** · 36 · 0 | 14 · 100 · 75 · M **1** | Her 2 (22f while Spent) doesn't fit the stagger |
| ❌ 31 | Bia | `1` | Blocked | 28 · **32** · 0 | 14 · 100 · **79** · M 1 |  |
| 32 | Zeus | `guard` | — | 28 · 32 · 0 | 14 · 100 · 79 · M 1 |  |
| 33 | Bia | `1+2` | Hits for 20; out of range (closes 800 mm in 15f, then 1 at 11f: 26f > 25f) → wall splat | **8** · 32 · 0 _wall splat_ | 14 · 100 · 79 · M **2** | Throws beat holding. Carried 1.5 widths into the lip |
| ❌ 34 | Bia | `dash` | — | 8 · 32 · 0 _wall splat_ | 14 · 100 · **82** · M 2 | Spent dashes are shorter. Out of range. No conversion |
| 35 | Zeus | `recover` | — | 8 · 32 · 0 | 14 · 100 · 82 · M 2 |  |
| 36 | Bia | `R1` | After 25f: Zeus guard +4; pending (16f), resolved later | 8 · **36** · 0 | 14 · 100 · 82 · M 2 |  |
| ❌ 37 | Zeus | `guard` | Perfect Guards Bia's R1 | 8 · 36 · 0 | 14 · 100 · **86** · M **1** |  |

Arena after: Section A: crater, layer-2 floor at 0/2 cracks · Wall A-lip: used once (next splat breaks it)

_Kratos and Nike arrive. The fight stops._

