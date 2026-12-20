# Zeus vs. Leonidas — the crown fight

Outcome: Decisive · [Notion](https://app.notion.com/p/4160596e1aaa810c930ddde090fd1f76) · Checked 2026-12-19

> **❌ Not legal yet: 15 beats break the rules.** Ledger claims (health, guard, Exhaustion, resources, stacks) (19).
> Everything else checks out, including arena state (sections, cracks, walls).

| Check | Result |
| --- | --- |
| Every input exists in the kit | ✅ |
| Tier, requirements, Sky Step limit, throws, interrupts, KOs | ✅ |
| Resource costs | ✅ |
| Arena state (sections, cracks, walls) | ✅ |
| Startup and landing frames | ✅ |
| Frame advantage | ✅ |
| Ledger claims (health, guard, Exhaustion, resources, stacks) | ❌ 19 |
| Follow-ups fit their windows | ✅ |
| Every attack resolves | ✅ |

## Problems

| Beat | Phase | Problem |
| --- | --- | --- |
| #5 Leonidas `1` | Life 1 — The Wall | Step 5: Leonidas exhaustion claimed 5, computed 4 |
| #9 Leonidas `2` | Life 1 — The Wall | Step 9: Leonidas exhaustion claimed 13, computed 12 |
| #13 Zeus | Life 1 — The Wall | Step 13: Leonidas exhaustion claimed 21, computed 20 |
| #17 Leonidas `4, air 2` | Life 1 — The Wall | Step 17: Zeus guard claimed 72, computed 80 |
| #17 Leonidas `4, air 2` | Life 1 — The Wall | Step 17: Leonidas exhaustion claimed 25, computed 21 |
| #24 | The Return | Step 24: Zeus guard claimed 72, computed 86 |
| #2 Leonidas `2` | Life 2 — The Press | Step 2: Zeus guard claimed 54, computed 71 |
| #4 Zeus `1` | Life 2 — The Press | Step 4: Zeus exhaustion claimed 8, computed 6 |
| #5 Leonidas `f+2` | Life 2 — The Press | Step 5: Zeus guard claimed 29, computed 46 |
| #7 Leonidas `2` | Life 2 — The Press | Step 7: Zeus guard claimed 11, computed 28 |
| #9 Zeus `1` | Life 2 — The Press | Step 9: Leonidas guard claimed 92, computed 93 |
| #9 Zeus `1` | Life 2 — The Press | Step 9: Zeus exhaustion claimed 12, computed 10 |
| #10 Leonidas `2` | Life 2 — The Press | Step 10: Zeus guard claimed 50, computed 10 |
| #10 Leonidas `2` | Life 2 — The Press | Step 10: Zeus state claimed stagger, computed null |
| #20 Leonidas `d, WR 2` | Life 2 — The Press | Step 20: Zeus guard claimed 34, computed 2 |
| #33 Leonidas `d, WR 2` | Life 2 — The Press | Step 33: Zeus guard claimed 18, computed 50 |
| #35 Leonidas `1` | Life 2 — The Press | Step 35: Zeus guard claimed 10, computed 42 |
| final | final | Final: Zeus guard claimed 10, computed 42 |
| final | final | Final: Zeus exhaustion claimed 12, computed 1 |

## Open rules

Not errors. The rules don't define these yet, so the validator can't check them.

- **#3 Zeus `1+2`**: Set by the choreography, not computed: Hold costs 2%/s; holding a stance isn't timed

## Provisional numbers

Checked, but with numbers that are still placeholders. Tune them in Notion.

- **Whole fight**: Clock on. Steps carry no timing, so beat lengths are provisional defaults: attacks take startup + 2f active + recovery (strike 16f, throw 24f, parry 20f, or the kit's own), movement tokens take rules.movement frames, dashes and sidesteps use each character's derived length.
- **Whole fight**: Guard regen is provisional: 60f without blocking, then +10/s, halved when Winded.

## Start → end

| Fighter | Start | End |
| --- | --- | --- |
| Zeus | Tier 0 · 88 HP · 100 guard · 0 Exh | Tier 0 · 44 HP · 42 guard · 1 Exh |
| Leonidas | Tier 2 · 100 HP · 100 guard · 0 Exh | Tier 2 · 7 HP · 100 guard · 100 Exh · Collapse · hold |

Arena at the end: Section yard: layer 1, 0/3 cracks · Wall storehouse: used once (next splat breaks it)

## Beat by beat

Bold = changed on that beat. ❌ = a problem listed above.

### 1 · Life 1 — The Wall

Start: Zeus: Tier 0 · 88 HP · 100 guard · 0 Exh · Leonidas: Tier 2 · 100 HP · 100 guard · 0 Exh  
Arena: Section yard: layer 1, 0/3 cracks · Wall storehouse: used once (next splat breaks it)

| # | Who | Input | Result | Zeus<br><sub>HP · Guard · Exh</sub> | Leonidas<br><sub>HP · Guard · Exh</sub> | Note |
| --- | --- | --- | --- | --- | --- | --- |
| 1 | Leonidas | `R1` | Enters Hold (Κρατέω) | 88 · 100 · 0 | 100 · 100 · 0 _enters hold_ | Κρατέω. Hold, front arc |
| 2 | Zeus | `walk in` | — | 88 · 100 · 0 | 100 · 100 · 0 |  |
| 3 | Zeus | `1+2` | Hits for 22 → soft knockdown; Leonidas: exhaustion 1; Leonidas leaves Hold (Κρατέω) | 88 · 100 · 0 | **78** · 100 · **1** _leaves hold_ | Throws beat Hold |
| 4 | Leonidas | `quick-rise` | — | 88 · 100 · 0 | 78 · 100 · 1 |  |
| ❌ 5 | Leonidas | `1` | After 20f: Leonidas Exhaustion −1; blocked | 88 · **92** · 0 | 78 · 100 · **4** |  |
| 6 | Zeus | `1` | Pending (9f), resolved later | 88 · 92 · 0 | 78 · 100 · 4 | The block-then-jab reset |
| 7 | Leonidas | `3` | Interrupts Zeus's 1; hits for 0 → stagger | 88 · 92 · **4** _stagger_ | 78 · 100 · 4 | Ἀσπίς catches the jab. A caught strike is a parried attack: 4% (rule 2026-12-19) |
| 8 | Leonidas | `2` | Hits for 12 | **76** · 92 · 4 | 78 · 100 · 4 |  |
| ❌ 9 | Leonidas | `2` | Whiffs | 76 · 92 · 4 | 78 · 100 · **12** | Zeus sidesteps |
| 10 | Zeus | `1` | Hits for 5 | 76 · 92 · 4 | **73** · 100 · 12 |  |
| 11 | Zeus | `1` | Hits for 5 | 76 · 92 · 4 | **68** · 100 · 12 |  |
| 12 | Leonidas | `3` | Pending (6f), resolved later | 76 · 92 · 4 | 68 · 100 · 12 | Ἀσπίς, reading a heavy |
| ❌ 13 | Zeus | — | Leonidas's 3 whiffs | 76 · 92 · 4 | 68 · 100 · **20** | Doesn't press |
| 14 | Zeus | `u+2` | After 30f: Zeus guard +5; hits for 13 → crumple | 76 · **97** · 4 | **55** · 100 · 20 _crumple_ |  |
| 15 | Zeus | `u+2` | Hits for 29 (conversion ×2.25 on crumple) → soft knockdown | 76 · 97 · 4 | **26** · 100 · 20 _downed_ |  |
| 16 | Leonidas | `quick-rise` | — | 76 · 97 · 4 | 26 · 100 · 20 |  |
| ❌ 17 | Leonidas | `4, air 2` | After 20f: Zeus guard +3; Leonidas Exhaustion −3; jumps; blocked | 76 · **80** · 4 | 26 · 100 · **21** | Ἄνωθεν. The jump token is the kit's provisional 4 |
| 18 | Zeus | `1+2` | Hits for 22 → soft knockdown | 76 · 80 · 4 | **4** · 100 · 21 _downed_ | Block punish |
| 19 | Leonidas | `quick-rise` | — | 76 · 80 · 4 | 4 · 100 · 21 |  |
| 20 | Leonidas | `R1` | Enters Hold (Κρατέω) | 76 · 80 · 4 | 4 · 100 · 21 _enters hold_ | Κρατέω |
| 21 | Zeus | `walk in` | After 14f: Zeus guard +1; Leonidas Exhaustion −1 | 76 · **81** · 4 | 4 · 100 · **20** |  |
| 22 | Zeus | `1+2` | After 30f: Zeus guard +5; Leonidas Exhaustion −5; hits for 22; Leonidas is bodiless → soft knockdown | 76 · **86** · 4 | **0** · 100 · **15** _bodiless_ | Death |

### 2 · The Return

Start: Zeus: Tier 0 · 76 HP · 86 guard · 4 Exh · Leonidas: Tier 2 · 0 HP · 100 guard · 15 Exh · hold  
Arena: Section yard: layer 1, 0/3 cracks · Wall storehouse: used once (next splat breaks it)

| # | Who | Input | Result | Zeus<br><sub>HP · Guard · Exh</sub> | Leonidas<br><sub>HP · Guard · Exh</sub> | Note |
| --- | --- | --- | --- | --- | --- | --- |
| 23 | Leonidas | `R1` | Leonidas respawns at 100 | 76 · 86 · 4 | **100** · 100 · **0** | Bodiless. He holds anyway: respawn |
| ❌ 24 | — | — | — | 76 · 86 · 4 | 100 · 100 · 0 | 60f rebuild where he fell |

### 3 · Life 2 — The Press

Start: Zeus: Tier 0 · 76 HP · 86 guard · 4 Exh · Leonidas: Tier 2 · 100 HP · 100 guard · 0 Exh · hold  
Arena: Section yard: layer 1, 0/3 cracks · Wall storehouse: used once (next splat breaks it)

| # | Who | Input | Result | Zeus<br><sub>HP · Guard · Exh</sub> | Leonidas<br><sub>HP · Guard · Exh</sub> | Note |
| --- | --- | --- | --- | --- | --- | --- |
| 1 | Leonidas | `dash` | — | 76 · 86 · 4 | 100 · 100 · **3** |  |
| ❌ 2 | Leonidas | `2` | After 16f: Zeus guard +3, Exhaustion −2; blocked | 76 · **71** · **2** | 100 · 100 · **7** |  |
| 3 | Zeus | `1` | Hits for 5 | 76 · 71 · 2 | **95** · 100 · 7 |  |
| ❌ 4 | Zeus | `1` | Blocked | 76 · 71 · **6** | 95 · **96** · 7 |  |
| ❌ 5 | Leonidas | `f+2` | Blocked | 76 · **46** · 6 | 95 · 96 · **11** |  |
| 6 | Zeus | `walk back` | — | 76 · 46 · 6 | 95 · 96 · 11 |  |
| ❌ 7 | Leonidas | `2` | After 30f: Leonidas guard +1; blocked | 76 · **28** · 6 | 95 · **97** · **15** |  |
| 8 | Zeus | `1` | Hits for 5 | 76 · 28 · 6 | **90** · 97 · 15 |  |
| ❌ 9 | Zeus | `1` | Blocked | 76 · 28 · **10** | 90 · **93** · 15 |  |
| ❌ 10 | Leonidas | `2` | Blocked | 76 · **10** · 10 | 90 · 93 · **19** | Guard break |
| 11 | Leonidas | `2` | Hits for 12 | **64** · 10 · 10 | 90 · 93 · 19 |  |
| 12 | Leonidas | `d` | — | 64 · 10 · 10 | 90 · 93 · 19 | Crouch. Zeus sidesteps |
| 13 | Leonidas | `WR 2` | Hits for 14 → soft knockdown | **50** · 10 · 10 _downed_ | 90 · 93 · 19 | Ἐπιστροφή hits both sides |
| 14 | Zeus | `quick-rise` | — | 50 · 10 · 10 | 90 · 93 · 19 | Leonidas +3 |
| 15 | Leonidas | `1` | After 20f: Zeus guard +3, Exhaustion −3; Leonidas guard +3; hits for 6 | **44** · **13** · **7** | 90 · **96** · 19 | Counter-hit on Zeus's rising jab |
| 16 | Leonidas | `dash` | — | 44 · 13 · 7 | 90 · 96 · **22** |  |
| 17 | Leonidas | `f+2` | After 16f: Zeus guard +3, Exhaustion −3; Leonidas guard +3; whiffs | 44 · **16** · **4** | 90 · **99** · **30** | Zeus sidesteps |
| 18 | Leonidas | `dash` | — | 44 · 16 · 4 | 90 · 99 · **33** |  |
| 19 | Leonidas | `f+2` | After 16f: Zeus guard +2, Exhaustion −2; Leonidas guard +1; whiffs | 44 · **18** · **2** | 90 · **100** · **41** |  |
| ❌ 20 | Leonidas | `d, WR 2` | Blocked | 44 · **2** · 2 | 90 · 100 · **45** |  |
| 21 | Leonidas | `2` | Whiffs | 44 · 2 · 2 | 90 · 100 · **53** _now Winded_ |  |
| 22 | Leonidas | `f+2` | Pending (18f), resolved later | 44 · 2 · 2 | 90 · 100 · 53 |  |
| 23 | Zeus | `b+1` | Interrupts Leonidas's f+2; hits for 0 → crumple | 44 · 2 · 2 | 90 · 100 · **57** _crumple_ | Parry → crumple |
| 24 | Zeus | `u+2` | Hits for 29 (conversion ×2.25 on crumple) → soft knockdown | 44 · 2 · 2 | **61** · 100 · 57 _downed_ |  |
| 25 | Leonidas | `quick-rise, f+2` | Whiffs | 44 · 2 · 2 | 61 · 100 · **65** |  |
| 26 | Zeus | `u+2` | Hits for 13 → crumple | 44 · 2 · 2 | **48** · 100 · 65 _crumple_ | Whiff punish |
| 27 | Zeus | `2` | Hits for 27 (conversion ×2.25 on crumple) → soft knockdown | 44 · 2 · 2 | **21** · 100 · 65 _downed_ |  |
| 28 | Leonidas | `dash` | — | 44 · 2 · 2 | 21 · 100 · **68** |  |
| 29 | Leonidas | `f+2` | After 16f: Zeus guard +2; whiffs | 44 · **4** · 2 | 21 · 100 · **76** _now Spent_ |  |
| 30 | — | — | — | 44 · 4 · 2 | 21 · 100 · 76 | Zeus doesn't punish |
| 31 | Leonidas | `dash` | — | 44 · 4 · 2 | 21 · 100 · **79** |  |
| 32 | Leonidas | `2` | After 16f: Zeus guard +3, Exhaustion −1; whiffs | 44 · **7** · **1** | 21 · 100 · **87** |  |
| ❌ 33 | Leonidas | `d, WR 2` | Blocked; guard break → stagger, guard refills to 50 | 44 · **50** · 1 _stagger_ | 21 · 100 · **91** |  |
| 34 | Leonidas | `f+2` | Whiffs | 44 · 50 · 1 | 21 · 100 · **99** |  |
| ❌ 35 | Leonidas | `1` | Blocked | 44 · **42** · 1 | 21 · 100 · **100** _now Collapse_ | Collapse |
| 36 | Zeus | `walk in` | — | 44 · 42 · 1 | 21 · 100 · 100 |  |
| 37 | Zeus | `d+2` | Hits for 14 → hard knockdown | 44 · 42 · 1 | **7** · 100 · 100 _downed_ |  |

