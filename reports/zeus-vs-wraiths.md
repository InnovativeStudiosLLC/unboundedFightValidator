# Zeus vs. Wraiths (Underworld)

Fight Ledger No. 2 · Outcome: Stall / Delay · [Notion](https://app.notion.com/p/3d90596e1aaa81aa95afe8ddad447f04) · Checked 2026-12-16

> **❌ Not legal yet: 4 beats break the rules.** Tier, requirements, Sky Step limit, throws, interrupts, KOs (3); Startup and landing frames (1).
> Everything else checks out, including arena state (sections, cracks, walls) and ledger claims (health, guard, exhaustion, resources, stacks).

| Check | Result |
| --- | --- |
| Every input exists in the kit | ✅ |
| Tier, requirements, Sky Step limit, throws, interrupts, KOs | ❌ 3 |
| Resource costs | ✅ |
| Arena state (sections, cracks, walls) | ✅ |
| Startup and landing frames | ❌ 1 |
| Frame advantage | ✅ |
| Ledger claims (health, guard, Exhaustion, resources, stacks) | ✅ |
| Follow-ups fit their windows | ✅ |
| Every attack resolves | ✅ |

## Problems

| Beat | Phase | Problem |
| --- | --- | --- |
| #8 Zeus `1` | Round 1 | W2 was already dispersed at #6 (Wraith rule: 1 conversion or 2 normal hits). The ledger continues as written (reported once per round) |
| #15 Zeus `(landing)` | Round 1 | Landing recovery after a landed R1→f+2: it now grants Rebound (no landing recovery, approved 2026-12-15). This beat predates that rule |
| #29 Zeus `1` | Round 1 | W9 was already dispersed at #28 (Wraith rule: 1 conversion or 2 normal hits). The ledger continues as written (reported once per round) |
| #4 Zeus `1` | Round 2 | W14 was already dispersed at #3 (Wraith rule: 1 conversion or 2 normal hits). The ledger continues as written (reported once per round) |

## Open rules

Not errors. The rules don't define these yet, so the validator can't check them.

- **Whole fight**: Exhaustion rest (60f idle, then −10%/s) isn't checked: steps carry no frame timing.
- **Whole fight**: Guard regeneration rate is undefined (Winded halves it). The validator assumes no regen.
- **Whole fight**: All frame data is 1v1. There's no rule for how many attackers can be in startup at once, so overlapping attacks aren't checked against each other.
- **#3 Zeus `b+1`**: The Exhaustion cost of an attack that gets interrupted is undefined (treated as none).
- **#3 Zeus `b+1`**: Zeus b+1 has no damage value (treated as 0).
- **#12 Zeus `f+2`**: Zeus f+2 has no damage value (treated as 0).
- **#17 W6 `1`**: Wraith 1 has no guard damage value (treated as 0).
- **#18 Zeus `3`**: Zeus 3 has no damage value (treated as 0).
- **#22 Zeus `R1→2`**: Zeus R1→2 has no damage value (treated as 0).
- **#35 Zeus `R1+3`**: Zeus R1+3 has no frame values defined.
- **#37 Zeus `R1→d+2`**: Zeus R1→d+2 has no damage value (treated as 0).
- **#37 Zeus `R1→d+2`**: Accepted as written, not computed: W12 dispersed by one Stormform AoE hit. Enhanced damage is undefined, and one normal wouldn't disperse a wraith under the two-normals rule.
- **Round 2**: Zeus starts the round with health 30: set by the choreography (rebuilt after the third death; 30 is the provisional loser's budget), not computed.
- **#9 Zeus `R1→d+2`**: Accepted as written, not computed: Five dispersed by one Stormform AoE hit; enhanced damage is undefined.
- **#25 Zeus `R1→d+2`**: Accepted as written, not computed: Five dispersed by one Stormform AoE hit; enhanced damage is undefined.

## Start → end

| Fighter | Start | End |
| --- | --- | --- |
| Zeus | Tier 3 · 20 HP · 100 guard · 0 Exh · Air conv. 95 | Tier 4 · 3 HP · 100 guard · 0 Exh · Storm 20 · Air conv. 102 |
| Wraiths | 27 total · 0 out | 27 total · 19 out |

Arena at the end: Section U1: crater, layer-2 floor at 0/2 cracks · Section U2: crater, layer-2 floor at 0/2 cracks · Wall lip A: used once (next splat breaks it) · Wall lip B: used once (next splat breaks it) · Wall lip C: used once (next splat breaks it)

## Beat by beat

Bold = changed on that beat. ❌ = a problem listed above.

### 1 · Round 1

Start: Zeus: Tier 3 · 20 HP · 100 guard · 0 Exh · Air conv. 95 · Wraiths: 27 total · 0 out  
Arena: Section U1: layer 1, 0/1 cracks · Section U2: layer 1, 0/1 cracks

| # | Who | Input | Result | Zeus<br><sub>HP · Guard · Exh</sub> | Wraiths<br><sub>out · changes</sub> | Note |
| --- | --- | --- | --- | --- | --- | --- |
| 1 | Zeus | `f+3` | F+3: empty slot, nothing comes out | 20 · 100 · 0 · Air conv. 95 | 0 out | He opens by pressing a button he doesn't own |
| 2 | W1 | `1` | Pending (18f), resolved later | 20 · 100 · 0 · Air conv. 95 | 0 out | Incoming |
| 3 | Zeus | `b+1` | Interrupts W1's 1; hits W1 → crumple | 20 · 100 · 0 · Air conv. 95 | 0 out · W1 crumple |  |
| 4 | Zeus | `2` | Hits W1 (conversion on crumple); W1 dispersed → soft knockdown | 20 · 100 · 0 · Air conv. 95 | **1 out** · W1 ✕ |  |
| 5 | Zeus | `1` | Hits W2 | 20 · 100 · 0 · Air conv. 95 | 1 out |  |
| 6 | Zeus | `2` | Hits W2; W2 dispersed → launch | 20 · 100 · 0 · Air conv. 95 | **2 out** · W2 ✕ | Launches W2 |
| 7 | W3 | `1` | Pending (18f), resolved later | 20 · 100 · 0 · Air conv. 95 | 2 out | Started during beat 6 |
| ❌ 8 | Zeus | `1` | Hits W2 (conversion on launch) → soft knockdown | 20 · 100 · 0 · Air conv. **96** | 2 out | Air conversion |
| 9 | W3 | — | 1 hits for 4 | **16** · 100 · 0 · Air conv. 96 | 2 out | The reach from beat 7 lands in jab recovery |
| 10 | W3 | `1+2` | Whiffs | 16 · 100 · 0 · Air conv. 96 | 2 out | Zeus sidesteps |
| 11 | Zeus | `u+2` | Hits W3 → crumple | 16 · 100 · 0 · Air conv. 96 | 2 out · W3 crumple |  |
| 12 | Zeus | `f+2` | Hits W3 (conversion on crumple); W3 dispersed → soft knockdown | 16 · 100 · 0 · Air conv. 96 | **3 out** · W3 ✕ |  |
| 13 | Zeus | `R1` | Sky Step | 16 · 100 · 0 · Air conv. 96 | 3 out |  |
| 14 | Zeus | `R1→f+2` | Hits W4; section U1 craters → ground bounce; Rebound available | 16 · 100 · 0 · Air conv. 96 | 3 out · W4 ground bounce | Crack 1 of 1. Floor breaks, sphere forms |
| ❌ 15 | Zeus | `(landing)` | Lands | 16 · 100 · 0 · Air conv. 96 | 3 out | Landing flattens the sphere into Pit 1. W4's bounce window expires unconverted |
| 16 | W5 | `2` | Hits for 6 → soft knockdown | **10** · 100 · 0 · Air conv. 96 _downed_ | 3 out | Lands in the landing recovery. Soft KD |
| 17 | W6 | `1` | Blocked | 10 · 100 · 0 · Air conv. 96 | 3 out | Zeus quick-rises and blocks |
| 18 | Zeus | `3` | Hits W6 → wall splat | 10 · 100 · 0 · Air conv. 96 | 3 out · W6 wall splat | Κεραυνός. W6 wall splats on lip segment A |
| 19 | Zeus | `2` | Hits W6 (conversion on wall splat); W6 dispersed → soft knockdown | 10 · 100 · 0 · Air conv. 96 | **4 out** · W6 ✕ |  |
| 20 | W4 | `1+2` | Hits for 3 → latch | **7** · 100 · 0 · Air conv. 96 _latched_ | 4 out | Started at beat 18. Latches in the heavy's recovery |
| 21 | Zeus | `R1` | Sky Step | 7 · 100 · 0 · Air conv. 96 | 4 out | Mashes out, Sky Steps, clears the lip |
| 22 | Zeus | `R1→2` | Hits W7 → launch | 7 · 100 · 0 · Air conv. 96 | 4 out · W7 launch | Launches W7 at the rim. 22f landing |
| 23 | Zeus | `1` | Hits W7 (conversion on launch); W7 dispersed → soft knockdown | 7 · 100 · 0 · Air conv. **97** | **5 out** · W7 ✕ | 22 + 9 fits the 35f launch |
| 24 | Zeus | `2` | Hits W8 → launch | 7 · 100 · 0 · Air conv. 97 | 5 out · W8 launch |  |
| 25 | Zeus | `1` | Hits W8 (conversion on launch); W8 dispersed → soft knockdown | 7 · 100 · 0 · Air conv. **98** | **6 out** · W8 ✕ |  |
| 26 | W9 | `1` | Hits for 4 | **3** · 100 · 0 · Air conv. 98 | 6 out | Lands in jab recovery |
| 27 | Zeus | `1` | Hits W9 | 3 · 100 · 0 · Air conv. 98 | 6 out | Beats any 18f button even from −2 |
| 28 | Zeus | `2` | Hits W9; W9 dispersed → launch | 3 · 100 · 0 · Air conv. 98 | **7 out** · W9 ✕ |  |
| ❌ 29 | Zeus | `1` | Hits W9 (conversion on launch) → soft knockdown | 3 · 100 · 0 · Air conv. **99** | 7 out |  |
| 30 | Zeus | `2` | Hits W10 → launch | 3 · 100 · 0 · Air conv. 99 | 7 out · W10 launch |  |
| 31 | Zeus | `1` | Hits W10 (conversion on launch); W10 dispersed → soft knockdown; Zeus reaches Tier 4 | 3 · 100 · 0 · Storm **0** · Air conv. **100** _Tier 4_ | **8 out** · W10 ✕ | Tier 4 unlocks |
| 32 | W11 | `1` | Perfect Guarded | 3 · 100 · 0 · Storm **15** · Air conv. 100 | 8 out |  |
| 33 | Zeus | `3` | Hits W11 | 3 · 100 · 0 · Storm 15 · Air conv. 100 | 8 out | Κεραυνός from Perfect Guard |
| 34 | W12 | `1` | Perfect Guarded | 3 · 100 · 0 · Storm **30** · Air conv. 100 | 8 out |  |
| 35 | Zeus | `R1+3` | Enters Stormform (Καταιγίδα) | 3 · 100 · 0 · Storm 30 · Air conv. 100 _enters stormform_ | 8 out | Καταιγίδα. Stormform I, first activation |
| 36 | Zeus | `R1` | Sky Step | 3 · 100 · 0 · Storm 30 · Air conv. 100 | 8 out |  |
| 37 | Zeus | `R1→d+2` | −25 stormCharge; hits W11; W11 dispersed → hard knockdown; hits W12 → hard knockdown; and 3 more; W12 out; Stormform (Καταιγίδα) ends | 3 · 100 · 0 · Storm **5** · Air conv. 100 _leaves stormform_ | **10 out** · W11 ✕, W12 ✕ | Enhanced, AoE. W11, W12 and three more dispersed. Stormform ends |
| 38 | Zeus | `(landing)` | Lands (28f) | 3 · 100 · 0 · Storm 5 · Air conv. 100 | 10 out |  |
| 39 | W13 | `1+2` | Hits for 3; Zeus down → latch | **0** · 100 · 0 · Storm 5 · Air conv. 100 _KO_ | 10 out | Latches in the landing. Third death |

Arena after: Section U1: crater, layer-2 floor at 0/2 cracks · Section U2: layer 1, 0/1 cracks · Wall lip A: used once (next splat breaks it)

_Thirteen wraiths dispersed. Zeus is Tier 4 with Storm Charge 5. Pit 1 open. Lip A marked._

### 2 · Round 2

Start: Zeus: Tier 4 · 0 HP · 100 guard · 0 Exh · Storm 5 · Air conv. 100 · KO · Wraiths: 27 total · 10 out  
Arena: Section U1: crater, layer-2 floor at 0/2 cracks · Section U2: layer 1, 0/1 cracks · Wall lip A: used once (next splat breaks it)

| # | Who | Input | Result | Zeus<br><sub>HP · Guard · Exh</sub> | Wraiths<br><sub>out · changes</sub> | Note |
| --- | --- | --- | --- | --- | --- | --- |
| 1 | W14 | `1` | Perfect Guarded | **30** · 100 · 0 · Storm **20** · Air conv. 100 | 10 out |  |
| 2 | Zeus | `3` | Hits W14 | 30 · 100 · 0 · Storm 20 · Air conv. 100 | 10 out |  |
| 3 | Zeus | `2` | Hits W14; W14 dispersed → launch | 30 · 100 · 0 · Storm 20 · Air conv. 100 | **11 out** · W14 ✕ | Launches W14 |
| ❌ 4 | Zeus | `1` | Hits W14 (conversion on launch) → soft knockdown | 30 · 100 · 0 · Storm 20 · Air conv. **101** | 11 out | Air conversion. W14 dispersed |
| 5 | W15 | `1` | Perfect Guarded | 30 · 100 · 0 · Storm **35** · Air conv. 101 | 11 out |  |
| 6 | W16 | `2` | Perfect Guarded | 30 · 100 · 0 · Storm **50** · Air conv. 101 | 11 out |  |
| 7 | Zeus | `R1+3` | Enters Stormform (Καταιγίδα) | 30 · 100 · 0 · Storm 50 · Air conv. 101 _enters stormform_ | 11 out |  |
| 8 | Zeus | `R1` | Sky Step | 30 · 100 · 0 · Storm 50 · Air conv. 101 | 11 out |  |
| 9 | Zeus | `R1→d+2` | −25 stormCharge; hits W15 → hard knockdown; hits W16 → hard knockdown; and 3 more; W15, W16 out | 30 · 100 · 0 · Storm **25** · Air conv. 101 | **13 out** · W15 ✕, W16 ✕ | Enhanced, AoE. Five dispersed |
| 10 | W17 | `1+2` | Hits for 3 → latch | **27** · 100 · 0 · Storm 25 · Air conv. 101 _latched_ | 13 out | Latches in the 28f landing |
| 11 | W18 | `d+2` | Hits for 6; section U2 craters → ground bounce | **21** · 100 · 0 · Storm 25 · Air conv. 101 _ground bounce_ | 13 out | Drag. Crack 1 of 1, sphere forms |
| 12 | W19 | `1` | Hits for 9 (conversion ×2.25 on ground bounce) → soft knockdown | **12** · 100 · 0 · Storm 25 · Air conv. 101 _downed_ | 13 out | Conversion inside the 30f bounce, 4 × 2.25. Pit 2 settles |
| 13 | W20 | `1` | Perfect Guarded | 12 · 100 · 0 · Storm **40** · Air conv. 101 | 13 out |  |
| 14 | Zeus | `3` | Hits W20 → wall splat | 12 · 100 · 0 · Storm 40 · Air conv. 101 | 13 out · W20 wall splat |  |
| 15 | Zeus | `2` | Hits W20 (conversion on wall splat); W20 dispersed → soft knockdown | 12 · 100 · 0 · Storm 40 · Air conv. 101 | **14 out** · W20 ✕ |  |
| 16 | W21 | `2` | Perfect Guarded | 12 · 100 · 0 · Storm **55** · Air conv. 101 | 14 out |  |
| 17 | Zeus | `3` | Hits W21 → wall splat | 12 · 100 · 0 · Storm 55 · Air conv. 101 | 14 out · W21 wall splat |  |
| 18 | Zeus | `2` | Hits W21 (conversion on wall splat); W21 dispersed → soft knockdown | 12 · 100 · 0 · Storm 55 · Air conv. 101 | **15 out** · W21 ✕ |  |
| 19 | W22 | `1` | Perfect Guarded | 12 · 100 · 0 · Storm **70** · Air conv. 101 | 15 out |  |
| 20 | Zeus | `R1` | Sky Step | 12 · 100 · 0 · Storm 70 · Air conv. 101 | 15 out | Sky Step, clears the lip |
| 21 | Zeus | `R1→2` | −25 stormCharge; hits W22 → launch; and 2 more | 12 · 100 · 0 · Storm **45** · Air conv. 101 | 15 out · W22 launch | Enhanced, AoE. Three launched at the rim. 22f landing |
| 22 | Zeus | `1` | Hits W22 (conversion on launch); W22 dispersed → soft knockdown | 12 · 100 · 0 · Storm 45 · Air conv. **102** | **16 out** · W22 ✕ | Converts one. The other two fall, downed |
| 23 | W23 | `1+2` | Hits for 3 → latch | **9** · 100 · 0 · Storm 45 · Air conv. 102 _latched_ | 16 out | Latches after the jab |
| 24 | Zeus | `R1` | Sky Step | 9 · 100 · 0 · Storm 45 · Air conv. 102 | 16 out | Mashes out |
| 25 | Zeus | `R1→d+2` | −25 stormCharge; hits W23 → hard knockdown; and 4 more; W23 out; Stormform (Καταιγίδα) ends | 9 · 100 · 0 · Storm **20** · Air conv. 102 _leaves stormform_ | **17 out** · W23 ✕ | Enhanced, AoE. Five dispersed. Stormform ends |
| 26 | W24 | `1+2` | Hits for 3 → latch | **6** · 100 · 0 · Storm 20 · Air conv. 102 _latched_ | 17 out | Latches in the 28f landing |
| 27 | W25 | `1+2` | Whiffs | 6 · 100 · 0 · Storm 20 · Air conv. 102 | 17 out | Zeus sidesteps |
| 28 | Zeus | `u+2` | Hits W25 → crumple | 6 · 100 · 0 · Storm 20 · Air conv. 102 | 17 out · W25 crumple |  |
| 29 | Zeus | `f+2` | Hits W25 (conversion on crumple); W25 dispersed → soft knockdown | 6 · 100 · 0 · Storm 20 · Air conv. 102 | **18 out** · W25 ✕ |  |
| 30 | W26 | `1+2` | Hits for 3 → latch | **3** · 100 · 0 · Storm 20 · Air conv. 102 _latched_ | 18 out | Latches in f+2 recovery |
| 31a | W27 | `2` | Pending (24f), resolved later | 3 · 100 · 0 · Storm 20 · Air conv. 102 _latched_ | 18 out | The one strike in the ring (Notion beat 31, split in two) |
| 31b | Zeus | `b+1` | Interrupts W27's 2; hits W27 → crumple | 3 · 100 · 0 · Storm 20 · Air conv. 102 | 18 out · W27 crumple | Parry pays no charge |
| 32 | Zeus | `2` | Hits W27 (conversion on crumple); W27 dispersed → soft knockdown | 3 · 100 · 0 · Storm 20 · Air conv. 102 | **19 out** · W27 ✕ |  |
| 33 | — | — | Hades: every wraith startup freezes | 3 · 100 · 0 · Storm 20 · Air conv. 102 | 19 out |  |

Arena after: Section U1: crater, layer-2 floor at 0/2 cracks · Section U2: crater, layer-2 floor at 0/2 cracks · Wall lip A: used once (next splat breaks it) · Wall lip B: used once (next splat breaks it) · Wall lip C: used once (next splat breaks it)

_No winner. Zeus at health 3, Storm Charge 20, five short of Stormform. Pits 1 and 2 open. Lips A, B, C marked._

