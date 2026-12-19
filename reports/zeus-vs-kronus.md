# Zeus vs. Kronus (Prequel Act 1)

Fight Ledger No. 1 · Outcome: Escape (Zeus leaves after Round 5) · [Notion](https://app.notion.com/p/3d60596e1aaa81a5b02dcd98b70cd1ee) · Checked 2026-12-19

> ⚠️ **DRAFT fixture.** Notion has prose only, no beat tables. Steps follow the prose in order; inputs the prose doesn't name are marked inferred. Numbers asserted are only the ones the prose states: gauge totals, Χρόνος stacks, jab startup, guard chip, arena cracks.

> **❌ Not legal yet: 8 beats break the rules.** Ledger claims (health, guard, Exhaustion, resources, stacks) (4); Tier, requirements, Sky Step limit, throws, interrupts, KOs (4); Arena state (sections, cracks, walls) (1).

| Check | Result |
| --- | --- |
| Every input exists in the kit | ✅ |
| Tier, requirements, Sky Step limit, throws, interrupts, KOs | ❌ 4 |
| Resource costs | ✅ |
| Arena state (sections, cracks, walls) | ❌ 1 |
| Startup and landing frames | ✅ |
| Frame advantage | ✅ |
| Ledger claims (health, guard, Exhaustion, resources, stacks) | ❌ 4 |
| Follow-ups fit their windows | ✅ |
| Every attack resolves | ✅ |

## Problems

≈ = the beat's input was inferred from prose, so the problem may be in the transcription.

| Beat | Phase | Problem |
| --- | --- | --- |
| #22 | Round 1 | Step 22: Kronus gauge claimed 87, computed 79 |
| #23 | Round 2 | Step 23: Kronus gauge claimed 176, computed 136 |
| #5 Kronus `d+2` | Round 3 — The Seal | Zeus was already KO'd at #4. The ledger continues as written (reported once per round) |
| #9 Kronus `3→f+3` | Round 4 — The Corner | Step 9: Zeus state claimed wallSplat, computed KO |
| #10 Kronus `2` | Round 4 — The Corner | Zeus was already KO'd at #9. The ledger continues as written (reported once per round) |
| #10 Kronus `2` | Round 4 — The Corner | Claims a conversion, but Zeus isn't in a convertible state |
| Round 5 — The Exit | Round 5 — The Exit | Round start: Zeus chronos claimed 5, computed 6 |
| #9 Zeus `3` | Round 5 — The Exit | Wall "pit lip" is already broken and can't be used again this round |
| #20 Zeus `2` ≈ | Round 5 — The Exit | Kronus was already KO'd at #19. The ledger continues as written (reported once per round) |

## Open rules

Not errors. The rules don't define these yet, so the validator can't check them.

- **Whole fight**: Kronus's Seal (Ἄναξ) drains 4 gauge/s, but steps carry no frame timing, so the drain isn't computed. gauge claims made while it's active are downgraded to warnings.
- **Whole fight**: Exhaustion rest (60f idle, then −10%/s) isn't checked: steps carry no frame timing.
- **Whole fight**: Guard regeneration rate is undefined (Winded halves it). The validator assumes no regen.
- **#5 Zeus `f+2` ≈**: Zeus f+2 has no damage value (treated as 0).
- **#7 Zeus `3`**: Zeus 3 has no damage value (treated as 0).
- **#9 Zeus `1`**: Damage taken through armour is undefined (full damage applied).
- **#11 Kronus**: Kronus b+2 has no damage value (treated as 0).
- **#12 Kronus `f+2`**: Kronus f+2 has no damage value (treated as 0).
- **#15 Kronus `2`**: Kronus: how "blocked" changes gauge is undefined (treated as no change).
- **#19 Zeus `R1→2` ≈**: Zeus R1→2 has no damage value (treated as 0).
- **#22**: Accepted as written, not computed: Round 1 to Zeus. The prose gives no health numbers and Zeus's strike damage is mostly unwritten.
- **Round 2**: Kronus starts the round with health 100, gauge 87: set by the choreography (Kronus rebuilds (no recovery-budget numbers; gauge as the prose states). Zeus's guard between rounds is unwritten, and the second 60% chip only fits a full guard), not computed.
- **Round 2**: Zeus starts the round with guard 100: set by the choreography (Kronus rebuilds (no recovery-budget numbers; gauge as the prose states). Zeus's guard between rounds is unwritten, and the second 60% chip only fits a full guard), not computed.
- **#3 Zeus `b+1`**: The Exhaustion cost of an attack that gets interrupted is undefined (treated as none).
- **#3 Zeus `b+1`**: Zeus b+1 has no damage value (treated as 0).
- **#23**: Accepted as written, not computed: Round 2 to Zeus.
- **Round 3 — The Seal**: Kronus starts the round with health 100, gauge 176: set by the choreography (Kronus rebuilds; gauge as the prose states), not computed.
- **#1 Kronus `R1`**: Kronus R1: Seal entry costs "meter to enter". No number is written, so nothing is charged.
- **#5 Kronus `d+2`**: Kronus d+2 has no damage value (treated as 0).
- **#9 Kronus `2`**: Kronus 2 has no damage value (treated as 0).
- **#14**: Accepted as written, not computed: Round 3 to Kronus.
- **#14**: Step 14: Kronus gauge claimed 169, computed 198 before Seal (Ἄναξ)'s untimed drain. Can't check.
- **Round 4 — The Corner**: Zeus starts the round with health 100: set by the choreography (Zeus rebuilds; he spends the budget on limb repair and the prose gives no number), not computed.
- **#13 Kronus `u+2`**: Kronus u+2 has no damage value (treated as 0).
- **#15**: Accepted as written, not computed: Round 4 to Kronus.
- **Round 5 — The Exit**: Zeus starts the round with health 100: set by the choreography (Zeus rebuilds; no number in the prose), not computed.
- **#14**: Set by the choreography, not computed: Gauge from damage taken has no rate; the prose says Kronus Seals at 20
- **#17**: Set by the choreography, not computed: Ἄναξ drains 4/s; 20 gauge lasts five seconds

## Provisional numbers

Checked, but with numbers that are still placeholders. Tune them in Notion.

- **#8 Kronus `3→f+3`**: Wall-splat reach after a carry is computed from provisional movement numbers (Space & Movement Baselines).

## Start → end

| Fighter | Start | End |
| --- | --- | --- |
| Zeus | Tier 3 · 100 HP · 100 guard · 0 Exh | Tier 3 · 100 HP · 40 guard · 21 Exh · Χρόνος 6 |
| Kronus | Tier 10 · 100 HP · 100 guard · 0 Exh · Gauge 0 | Tier 10 · 0 HP · 100 guard · 56 Exh · Gauge 0 · Winded · KO |

Arena at the end: Section marble: crater, layer-3 floor at 0/3 cracks · Wall pillar A: broken · Wall pillar B: broken · Wall pit lip: broken · Wall inner lip: broken

## Beat by beat

Bold = changed on that beat. ❌ = a problem listed above. ≈ = input inferred from prose.

### 1 · Round 1

Start: Zeus: Tier 3 · 100 HP · 100 guard · 0 Exh · Kronus: Tier 10 · 100 HP · 100 guard · 0 Exh · Gauge 0  
Arena: Section marble: layer 1, 0/5 cracks · Wall pillar A: intact · Wall pillar B: intact

| # | Who | Input | Result | Zeus<br><sub>HP · Guard · Exh</sub> | Kronus<br><sub>HP · Guard · Exh</sub> | Note |
| --- | --- | --- | --- | --- | --- | --- |
| 1 | Kronus | `walk in` | — | 100 · 100 · 0 | 100 · 100 · 0 · Gauge 0 | Walk 4 is his only travel |
| 2 | Zeus | `dash, dash` | — | 100 · 100 · **6** | 100 · 100 · 0 · Gauge 0 | Dashes in and out, baiting |
| 3 | Kronus | `2` | Whiffs | 100 · 100 · 6 | 100 · 100 · **8** · Gauge 0 | Heavy at max range: screen control |
| 4 | Zeus | `u+2` | Hits for 13 → crumple | 100 · 100 · 6 | **87** · 100 · 8 · Gauge 0 _crumple_ | Punishes the 22f recovery |
| 5 ≈ | Zeus | `f+2` | Hits for 0 (conversion ×2.25 on crumple) → wall splat | 100 · 100 · 6 | 87 · 100 · 8 · Gauge 0 _wall splat_ | Conversion into pillar A. Wall splat |
| 6 | Zeus | `dash` | — | 100 · 100 · **9** | 87 · 100 · 8 · Gauge 0 _wall splat_ | Closes: splats are range-gated |
| 7 | Zeus | `3` | Hits for 0 (conversion ×2.25 on wall splat); wall pillar A breaks → wall break; Πέδων zone 1, placed by Zeus's own combo | 100 · 100 · 9 | 87 · 100 · 8 · Gauge 0 | Κεραυνός. Pillar A breaks |
| 8 | Kronus | `rise, b+2` | Pending (20f), resolved later | 100 · 100 · 9 | 87 · 100 · 8 · Gauge 0 | Advances behind armour |
| 9 | Zeus | `1` | Absorbed for 5 | 100 · 100 · 9 | **82** · 100 · 8 · Gauge **20** |  |
| 10 | Zeus | `1` | Absorbed for 5 | 100 · 100 · 9 | **77** · 100 · 8 · Gauge **40** | Two jabs into armour: +40 |
| 11 | Kronus | — | B+2 hits for 0 | 100 · 100 · 9 | 77 · 100 · 8 · Gauge **48** | b+2 lands |
| 12 | Kronus | `f+2` | Hits for 0 → stagger | 100 · 100 · 9 _stagger_ | 77 · 100 · 8 · Gauge **54** |  |
| 13 | Kronus | `1+2` | Χρόνος 1; hits for 45 → hard knockdown | **55** · 100 · 9 · Χρόνος **1** _downed_ | 77 · 100 · 8 · Gauge **79** | 45 damage, hard KD, Χρόνος stack 1 |
| 14 | Zeus | `rise` | — | 55 · 100 · 9 · Χρόνος 1 | 77 · 100 · 8 · Gauge 79 |  |
| 15 | Kronus | `2` | Blocked | 55 · **70** · 9 · Χρόνος 1 | 77 · 100 · **12** · Gauge 79 |  |
| 16 | Kronus | `2` | Blocked | 55 · **40** · 9 · Χρόνος 1 | 77 · 100 · **16** · Gauge 79 | Two blocked heavies: 60% of Zeus's guard |
| 17 | Zeus | `R1` | Sky Step | 55 · 40 · 9 · Χρόνος 1 | 77 · 100 · 16 · Gauge 79 | Has to leave. Sky Step is his only exit |
| 18 | — | — | Kronus could contest the air with Ἅρπαγος for 30. He declines | 55 · 40 · 9 · Χρόνος 1 | 77 · 100 · 16 · Gauge 79 |  |
| 19 ≈ | Zeus | `R1→2` | Hits for 0 → launch | 55 · 40 · 9 · Χρόνος 1 | 77 · 100 · 16 · Gauge 79 _launch_ | Launcher |
| 20 ≈ | Zeus | `2` | Hits for 27 (conversion ×2.25 on launch); section marble cracks → ground bounce | 55 · 40 · 9 · Χρόνος 1 | **50** · 100 · 16 · Gauge 79 _ground bounce_ | Into a ground bounce. Marble at 1 of 5 |
| 21 ≈ | Zeus | `u+2` | Hits for 29 (conversion ×2.25 on ground bounce) → soft knockdown | 55 · 40 · 9 · Χρόνος 1 | **21** · 100 · 16 · Gauge 79 _downed_ | Conversion |
| ❌ 22 | — | — | Kronus out | 55 · 40 · 9 · Χρόνος 1 | 21 · 100 · 16 · Gauge 79 _KO_ | Kronus rebuilds at 87 gauge, one zone, one permanent stack |

Arena after: Section marble: layer 1, 1/5 cracks · Wall pillar A: broken · Wall pillar B: intact

### 2 · Round 2

Start: Zeus: Tier 3 · 55 HP · 40 guard · 9 Exh · Χρόνος 1 · Kronus: Tier 10 · 21 HP · 100 guard · 16 Exh · Gauge 79 · KO  
Arena: Section marble: layer 1, 1/5 cracks · Wall pillar A: broken · Wall pillar B: intact

| # | Who | Input | Result | Zeus<br><sub>HP · Guard · Exh</sub> | Kronus<br><sub>HP · Guard · Exh</sub> | Note |
| --- | --- | --- | --- | --- | --- | --- |
| 1 | — | — | Kronus opens in the rubble of pillar A: Πέδων zone 1, +8 armour threshold | 55 · **100** · 9 · Χρόνος 1 | **100** · 100 · 16 · Gauge **87** |  |
| 2 | Kronus | `1` | Pending (12f), resolved later | 55 · 100 · 9 · Χρόνος 1 | 100 · 100 · 16 · Gauge 87 | The armoured jab that absorbs anything |
| 3 | Zeus | `b+1` | Interrupts Kronus's 1; hits for 0 → crumple | 55 · 100 · 9 · Χρόνος 1 | 100 · 100 · 16 · Gauge 87 _crumple_ | Parry crumples on success. 7f + 1 Χρόνος |
| 4 ≈ | Zeus | `2` | Hits for 27 (conversion ×2.25 on crumple); section marble cracks → ground bounce | 55 · 100 · 9 · Χρόνος 1 | **73** · 100 · 16 · Gauge 87 _ground bounce_ | Conversion. Marble at 2 of 5 |
| 5 ≈ | Kronus | `rise` | — | 55 · 100 · 9 · Χρόνος 1 | 73 · 100 · 16 · Gauge 87 |  |
| 6 | Zeus | `u+2` | Hits for 13 → crumple | 55 · 100 · 9 · Χρόνος 1 | **60** · 100 · 16 · Gauge 87 _crumple_ |  |
| 7 | Zeus | `f+2` | Hits for 0 (conversion ×2.25 on crumple) → wall splat | 55 · 100 · 9 · Χρόνος 1 | 60 · 100 · 16 · Gauge 87 _wall splat_ | Ragdoll into pillar B. Wall splat |
| 8 ≈ | Zeus | `3` | Hits for 0 (conversion ×2.25 on wall splat); wall pillar B breaks → wall break; Πέδων zone 2 | 55 · 100 · 9 · Χρόνος 1 | 60 · 100 · 16 · Gauge 87 | Then wall break |
| 9 | Kronus | `rise, b+2` | Pending (20f), resolved later | 55 · 100 · 9 · Χρόνος 1 | 60 · 100 · 16 · Gauge 87 | Advances behind b+2 |
| 10 | Zeus | `1` | Absorbed for 5 | 55 · 100 · 9 · Χρόνος 1 | **55** · 100 · 16 · Gauge **107** | Jab is 10f with one Χρόνος stack |
| 11 | Zeus | `1` | Absorbed for 5 | 55 · 100 · 9 · Χρόνος 1 | **50** · 100 · 16 · Gauge **127** | +40 |
| 12 | Kronus | — | B+2 hits for 0 | 55 · 100 · 9 · Χρόνος 1 | 50 · 100 · 16 · Gauge **135** |  |
| 13 | Kronus | `f+2` | Hits for 0 → stagger | 55 · 100 · 9 · Χρόνος 1 _stagger_ | 50 · 100 · 16 · Gauge **141** |  |
| 14 | Kronus | `1+2` | Χρόνος 2; hits for 45 → hard knockdown | **10** · 100 · 9 · Χρόνος **2** _downed_ | 50 · 100 · 16 · Gauge **166** | Χρόνος stack 2. Jab now 11f, dashes −16% |
| 15 | Zeus | `rise` | — | 10 · 100 · 9 · Χρόνος 2 | 50 · 100 · 16 · Gauge 166 |  |
| 16 | Kronus | `2` | Blocked | 10 · **70** · 9 · Χρόνος 2 | 50 · 100 · **20** · Gauge 166 |  |
| 17 | Kronus | `2` | Blocked | 10 · **40** · 9 · Χρόνος 2 | 50 · 100 · **24** · Gauge 166 | 60% guard again |
| 18 | Zeus | `R1` | Sky Step | 10 · 40 · 9 · Χρόνος 2 | 50 · 100 · 24 · Gauge 166 | Sky Steps out |
| 19 | Kronus | `R1+1+2` | −30 gauge; whiffs | 10 · 40 · 9 · Χρόνος 2 | 50 · 100 · **32** · Gauge **136** | Ἅρπαγος, finally, and it whiffs. −28 |
| 20 ≈ | Zeus | `2` | Hits for 12 → launch | 10 · 40 · 9 · Χρόνος 2 | **38** · 100 · 32 · Gauge 136 _launch_ | Punishes with a launcher |
| 21 ≈ | Zeus | `R1` | Sky Step | 10 · 40 · 9 · Χρόνος 2 | 38 · 100 · 32 · Gauge 136 _launch_ |  |
| 22 ≈ | Zeus | `R1→f+2` | Hits for 32 (conversion ×2.25 on launch); section marble cracks → ground bounce; Rebound available | 10 · 40 · 9 · Χρόνος 2 | **6** · 100 · 32 · Gauge 136 _ground bounce_ | Into a ground bounce. Marble at 3 of 5 |
| ❌ 23 | — | — | Kronus out | 10 · 40 · 9 · Χρόνος 2 | 6 · 100 · 32 · Gauge 136 _KO_ | Kronus rebuilds at 176 gauge, two stacks, two zones, two pillars gone |

Arena after: Section marble: layer 1, 3/5 cracks · Wall pillar A: broken · Wall pillar B: broken

### 3 · Round 3 — The Seal

Start: Zeus: Tier 3 · 10 HP · 40 guard · 9 Exh · Χρόνος 2 · Kronus: Tier 10 · 6 HP · 100 guard · 32 Exh · Gauge 136 · KO  
Arena: Section marble: layer 1, 3/5 cracks · Wall pillar A: broken · Wall pillar B: broken

| # | Who | Input | Result | Zeus<br><sub>HP · Guard · Exh</sub> | Kronus<br><sub>HP · Guard · Exh</sub> | Note |
| --- | --- | --- | --- | --- | --- | --- |
| 1 | Kronus | `R1` | Enters Seal (Ἄναξ) | 10 · 40 · 9 · Χρόνος 2 | **100** · 100 · 32 · Gauge **176** _enters seal_ | Ἄναξ. Four widths. Drain 4/sec |
| 2 | — | — | Zeus's dashes are down 16%, and Ἄναξ restored Kronus's sidestep | 10 · 40 · 9 · Χρόνος 2 | 100 · 100 · 32 · Gauge 176 |  |
| 3 | Zeus | `R1` | Sky Step | 10 · 40 · 9 · Χρόνος 2 | 100 · 100 · 32 · Gauge 176 | Jump height cut 40% |
| 4 | Kronus | `R1+1+2` | −20 gauge; hits for 55; Zeus down → hard knockdown | **0** · 40 · 9 · Χρόνος 2 _KO_ | 100 · 100 · 32 · Gauge **156** | Ἅρπαγος at +30% range. It connects |
| ❌ 5 | Kronus | `d+2` | Hits for 0; section marble cracks → ground bounce | 0 · 40 · 9 · Χρόνος 2 _KO_ | 100 · 100 · 32 · Gauge **162** | Kronus cracks his own floor on purpose |
| 6 | Kronus | `d+2` | Hits for 0 (conversion ×2.25 on ground bounce); section marble craters → soft knockdown | 0 · 40 · 9 · Χρόνος 2 _KO_ | 100 · 100 · 32 · Gauge **168** | Marble breaks. Both land in the pit |
| 7 | Kronus | `3` | Χρόνος 3; hits for 35 | 0 · 40 · 9 · Χρόνος **3** _KO_ | 100 · 100 · 32 · Gauge **193** | Δεσμός |
| 8 | Kronus | `3→f+3` | −14 gauge; hits for 22; in range (closes 40 mm in 3f, then b+1 at 11f: 14f ≤ 25f) → wall splat | 0 · 40 · 9 · Χρόνος 3 _KO_ | 100 · 100 · 32 · Gauge **179** | Wall carry into the lip: his first wall splat of the fight |
| 9 | Kronus | `2` | Hits for 0 (conversion ×2.25 on wall splat) → soft knockdown | 0 · 40 · 9 · Χρόνος 3 _KO_ | 100 · 100 · 32 · Gauge **187** | 22f heavy at 2.25x |
| 10 | Zeus | `R1` | Sky Step | 0 · 40 · 9 · Χρόνος 3 _KO_ | 100 · 100 · 32 · Gauge 187 | Tries the vertical escape |
| 11 | Kronus | `R1+1+2` | −20 gauge; hits for 55 → hard knockdown | 0 · 40 · 9 · Χρόνος 3 _KO_ | 100 · 100 · 32 · Gauge **167** | Ἅρπαγος pulls him back down |
| 12 | Kronus | `f+2` | Hits for 0 → stagger | 0 · 40 · 9 · Χρόνος 3 _KO_ | 100 · 100 · 32 · Gauge **173** |  |
| 13 | Kronus | `1+2` | Χρόνος 4; hits for 45 → hard knockdown | 0 · 40 · 9 · Χρόνος **4** _KO_ | 100 · 100 · 32 · Gauge **198** | Stack 4 |
| 14 | — | — |  out | 0 · 40 · 9 · Χρόνος 4 _KO_ | 100 · 100 · 32 · Gauge 198 | He never spends Καταπίνω. Kills a god sitting on 169 gauge. Zeus's jab is 13f |
| 15 | — | — | Kronus leaves Seal (Ἄναξ) | 0 · 40 · 9 · Χρόνος 4 _KO_ | 100 · 100 · 32 · Gauge 198 _leaves seal_ |  |

Arena after: Section marble: crater, layer-2 floor at 0/3 cracks · Wall pillar A: broken · Wall pillar B: broken · Wall pit lip: used once (next splat breaks it)

### 4 · Round 4 — The Corner

Start: Zeus: Tier 3 · 0 HP · 40 guard · 9 Exh · Χρόνος 4 · KO · Kronus: Tier 10 · 100 HP · 100 guard · 32 Exh · Gauge 198  
Arena: Section marble: crater, layer-2 floor at 0/3 cracks · Wall pillar A: broken · Wall pillar B: broken · Wall pit lip: used once (next splat breaks it)

| # | Who | Input | Result | Zeus<br><sub>HP · Guard · Exh</sub> | Kronus<br><sub>HP · Guard · Exh</sub> | Note |
| --- | --- | --- | --- | --- | --- | --- |
| 1 | Zeus | `dash` | — | **100** · 40 · **12** · Χρόνος 4 | 100 · 100 · 32 · Gauge 198 | Across zone 2: dash −25% on top of −32%. He arrives slow |
| 2 | Kronus | `f+2` | Hits for 0 → stagger | 100 · 40 · 12 · Χρόνος 4 _stagger_ | 100 · 100 · 32 · Gauge **204** | Whiff-punishes |
| 3 | Kronus | `1+2` | Χρόνος 5; hits for 45 → hard knockdown | **55** · 40 · 12 · Χρόνος **5** _downed_ | 100 · 100 · 32 · Gauge **229** | Stack 5. That's the corner |
| 4 ≈ | Zeus | `rise, R1` | Sky Step | 55 · 40 · 12 · Χρόνος 5 | 100 · 100 · 32 · Gauge 229 | Sky Steps |
| 5 ≈ | Zeus | `R1→2` | Hits for 0 → launch | 55 · 40 · 12 · Χρόνος 5 | 100 · 100 · 32 · Gauge 229 _launch_ | Launches |
| 6 ≈ | Zeus | `2` | Hits for 27 (conversion ×2.25 on launch); section marble cracks → ground bounce | 55 · 40 · 12 · Χρόνος 5 | **73** · 100 · 32 · Gauge 229 _ground bounce_ | Converts with a ground bounce into the pit, and lands in the basin with Kronus |
| 7 | Kronus | `rise, R1` | Enters Seal (Ἄναξ) | 55 · 40 · 12 · Χρόνος 5 | 73 · 100 · 32 · Gauge 229 _enters seal_ | Ἄναξ inside the pit. Jump −40% puts the lip out of reach |
| 8 | Kronus | `3` | Χρόνος 6; hits for 35 | **20** · 40 · 12 · Χρόνος **6** | 73 · 100 · 32 · Gauge **254** |  |
| ❌ 9 | Kronus | `3→f+3` | −14 gauge; hits for 22; Zeus down; wall pit lip breaks → wall break | **0** · 40 · 12 · Χρόνος 6 _KO_ | 73 · 100 · 32 · Gauge **240** | Grab into wall carry into the lip. Splat |
| ❌ 10 | Kronus | `2` | Hits for 0 | 0 · 40 · 12 · Χρόνος 6 _KO_ | 73 · 100 · 32 · Gauge **248** | Conversion |
| 11 | Zeus | `R1` | Sky Step | 0 · 40 · 12 · Χρόνος 6 _KO_ | 73 · 100 · 32 · Gauge 248 | Sky Steps and does not clear |
| 12 | Kronus | `R1+1+2` | −20 gauge; hits for 55 → hard knockdown | 0 · 40 · 12 · Χρόνος 6 _KO_ | 73 · 100 · 32 · Gauge **228** | Ἅρπαγος takes him back down |
| 13 | Kronus | `u+2` | Hits for 0 → crumple | 0 · 40 · 12 · Χρόνος 6 _KO_ | 73 · 100 · 32 · Gauge **234** |  |
| 14 | Kronus | `R1+3` | Spends all 234 gauge; Χρόνος 6; hits for 880 (conversion ×2.25 on crumple) → soft knockdown | 0 · 40 · 12 · Χρόνος 6 _KO_ | 73 · 100 · 32 · Gauge **0** | Καταπίνω (Δικαστής) for the entire gauge |
| 15 | — | — |  out; Kronus leaves Seal (Ἄναξ) | 0 · 40 · 12 · Χρόνος 6 _KO_ | 73 · 100 · 32 · Gauge 0 _leaves seal_ |  |

Arena after: Section marble: crater, layer-2 floor at 1/3 cracks · Wall pillar A: broken · Wall pillar B: broken · Wall pit lip: broken

### 5 · Round 5 — The Exit

Start: Zeus: Tier 3 · 0 HP · 40 guard · 12 Exh · Χρόνος 6 · KO · Kronus: Tier 10 · 73 HP · 100 guard · 32 Exh · Gauge 0  
Arena: Section marble: crater, layer-2 floor at 1/3 cracks · Wall pillar A: broken · Wall pillar B: broken · Wall pit lip: broken

| # | Who | Input | Result | Zeus<br><sub>HP · Guard · Exh</sub> | Kronus<br><sub>HP · Guard · Exh</sub> | Note |
| --- | --- | --- | --- | --- | --- | --- |
| 1 | Zeus | `dash, dash` | — | **100** · 40 · **18** · Χρόνος 6 | 73 · 100 · 32 · Gauge 0 | Feint 1: dash in, dash back |
| 2 | Kronus | `b+2` | Whiffs | 100 · 40 · 18 · Χρόνος 6 | 73 · 100 · **40** · Gauge 0 | Bites, whiffs |
| 3 | Zeus | `dash, sidestep` | — | 100 · 40 · **21** · Χρόνος 6 | 73 · 100 · 40 · Gauge 0 | Feint 2 |
| 4 | Kronus | `f+2` | Whiffs | 100 · 40 · 21 · Χρόνος 6 | 73 · 100 · **48** · Gauge 0 |  |
| 5 | Zeus | `R1` | Sky Step | 100 · 40 · 21 · Χρόνος 6 | 73 · 100 · 48 · Gauge 0 | Feint 3: straight up |
| 6 | Kronus | `1+2 (air)` | Whiffs | 100 · 40 · 21 · Χρόνος 6 | 73 · 100 · **56** · Gauge 0 _now Winded_ | His only anti-air without meter. Whiffs at −24 |
| 7 ≈ | Zeus | `R1→2` | Hits for 0 → launch | 100 · 40 · 21 · Χρόνος 6 | 73 · 100 · 56 · Gauge 0 _launch_ | Launcher |
| 8 ≈ | Zeus | `2` | Hits for 27 (conversion ×2.25 on launch); section marble cracks → ground bounce | 100 · 40 · 21 · Χρόνος 6 | **46** · 100 · 56 · Gauge 0 _ground bounce_ | Ground bounce |
| ❌ 9 | Zeus | `3` | Hits for 0 (conversion ×2.25 on ground bounce) → soft knockdown | 100 · 40 · 21 · Χρόνος 6 | 46 · 100 · 56 · Gauge 0 _downed_ | Κεραυνός into the lip |
| 10 ≈ | Zeus | `2` | Hits for 12; section marble craters → launch | 100 · 40 · 21 · Χρόνος 6 | **34** · 100 · 56 · Gauge 0 _launch_ | Conversion. The pit floor breaks: a second basin inside the first |
| 11 | Kronus | `rise, 2` | Pending (22f), resolved later | 100 · 40 · 21 · Χρόνος 6 | 34 · 100 · 56 · Gauge 0 | Rises behind armour; Zeus refuses to feed it |
| 12 | Zeus | `b+1` | Interrupts Kronus's 2; hits for 0 → crumple | 100 · 40 · 21 · Χρόνος 6 | 34 · 100 · 56 · Gauge 0 _crumple_ | Parry → crumple |
| 13 ≈ | Zeus | `2` | Hits for 27 (conversion ×2.25 on crumple) → soft knockdown | 100 · 40 · 21 · Χρόνος 6 | **7** · 100 · 56 · Gauge 0 _downed_ | Conversion |
| 14 | — | — | Kronus: gauge 20 | 100 · 40 · 21 · Χρόνος 6 | 7 · 100 · 56 · Gauge **20** |  |
| 15 | Kronus | `rise, R1` | Enters Seal (Ἄναξ) | 100 · 40 · 21 · Χρόνος 6 | 7 · 100 · 56 · Gauge 20 _enters seal_ | Seals at 20 gauge: under five seconds |
| 16 | Zeus | `walk back` | — | 100 · 40 · 21 · Χρόνος 6 | 7 · 100 · 56 · Gauge 20 | Backs off and waits it out |
| 17 | — | — | Kronus: gauge 0 | 100 · 40 · 21 · Χρόνος 6 | 7 · 100 · 56 · Gauge **0** |  |
| 18 | Kronus | `seal exit` | Leaves Seal (Ἄναξ) | 100 · 40 · 21 · Χρόνος 6 | 7 · 100 · 56 · Gauge 0 _leaves seal_ | The Seal collapses: the 10-frame exit window |
| 19 | Zeus | `u+2` | Hits for 13; Kronus down → crumple | 100 · 40 · 21 · Χρόνος 6 | **0** · 100 · 56 · Gauge 0 _KO_ | He punishes the exit, not the entry |
| ❌ 20 ≈ | Zeus | `2` | Hits for 27 (conversion ×2.25 on crumple) → wall splat | 100 · 40 · 21 · Χρόνος 6 | 0 · 100 · 56 · Gauge 0 _KO_ | Ragdoll into the lip |
| 21 | Zeus | `3` | Hits for 0 (conversion ×2.25 on wall splat); wall inner lip breaks → wall break | 100 · 40 · 21 · Χρόνος 6 | 0 · 100 · 56 · Gauge 0 _KO_ | Κεραυνός. Kronus to both knees |
| 22 | — | — | And then Zeus leaves | 100 · 40 · 21 · Χρόνος 6 | 0 · 100 · 56 · Gauge 0 _KO_ |  |

Arena after: Section marble: crater, layer-3 floor at 0/3 cracks · Wall pillar A: broken · Wall pillar B: broken · Wall pit lip: broken · Wall inner lip: broken

