# Zeus vs. Zelus (the Sky Step)

Fight Ledger No. 5 · Outcome: Decisive · [Notion](https://app.notion.com/p/3d90596e1aaa814b9b13ce656904a1d0) · Checked 2026-12-19

> **✅ Legal.** Every beat checks out under the current kits, with 5 open rule(s) noted below.

| Check | Result |
| --- | --- |
| Every input exists in the kit | ✅ |
| Tier, requirements, Sky Step limit, throws, interrupts, KOs | ✅ |
| Resource costs | ✅ |
| Arena state (sections, cracks, walls) | ✅ |
| Startup and landing frames | ✅ |
| Frame advantage | ✅ |
| Ledger claims (health, guard, Exhaustion, resources, stacks) | ✅ |
| Follow-ups fit their windows | ✅ |
| Every attack resolves | ✅ |

## Open rules

Not errors. The rules don't define these yet, so the validator can't check them.

- **Whole fight**: Bia's momentum decays after 120f without contact, but steps carry no frame timing, so decay isn't checked.
- **Whole fight**: Exhaustion rest (60f idle, then −10%/s) and guard regen (60f without blocking, then +10/s, halved when Winded) aren't checked: steps carry no frame timing.
- **#24 Zelus `walk back`**: Set by the choreography, not computed: Several seconds of standoff: both rest
- **#24 Zelus `walk back`**: Set by the choreography, not computed: Several seconds of standoff: both rest
- **#28 Zeus `R1→1+2`**: Zeus R1→1+2 has no hit state or hit advantage; set env.terminal on the step.

## Start → end

| Fighter | Start | End |
| --- | --- | --- |
| Zeus | Tier 0 · 100 HP · 100 guard · 0 Exh | Tier 1 · 36 HP · 95 guard · 0 Exh |
| Zelus | Tier 2 · 100 HP · 100 guard · 0 Exh | Tier 2 · 84 HP · 100 guard · 0 Exh |
| Bia | Tier 2 · 100 HP · 100 guard · 0 Exh · M 0 | Tier 2 · 100 HP · 100 guard · 0 Exh · M 1 |

Arena at the end: Section site: layer 1, 2/3 cracks

## Beat by beat

Bold = changed on that beat. ❌ = a problem listed above.

### 1 · The Plan

Start: Zeus: Tier 0 · 100 HP · 100 guard · 0 Exh · Zelus: Tier 2 · 100 HP · 100 guard · 0 Exh · Bia: Tier 2 · 100 HP · 100 guard · 0 Exh · M 0  
Arena: Section site: layer 1, 0/3 cracks

| # | Who | Input | Result | Zeus<br><sub>HP · Guard · Exh</sub> | Zelus<br><sub>HP · Guard · Exh</sub> | Bia<br><sub>HP · Guard · Exh</sub> | Note |
| --- | --- | --- | --- | --- | --- | --- | --- |
| 1 | Zelus | `walk back` | — | 100 · 100 · 0 | 100 · 100 · 0 | 100 · 100 · 0 · M 0 |  |
| 2 | Zeus | `dash` | — | 100 · 100 · **3** | 100 · 100 · 0 | 100 · 100 · 0 · M 0 |  |
| 3 | Zeus | `f+1` | Whiffs | 100 · 100 · **11** | 100 · 100 · 0 | 100 · 100 · 0 · M 0 |  |
| 4 | Zelus | `b+1` | Stores Zeus's f+1; hits for 7 | **93** · 100 · 11 | 100 · 100 · 0 | 100 · 100 · 0 · M 0 | Whiff punish: stores f+1 |
| 5 | Zelus | `d+1` | Hits for 6 | **87** · 100 · 11 | 100 · 100 · 0 | 100 · 100 · 0 · M 0 | Hits low |
| 6 | Zelus | `1` | Pending (10f), resolved later | 87 · 100 · 11 | 100 · 100 · 0 | 100 · 100 · 0 · M 0 |  |
| 7 | Zeus | `b+1` | Interrupts Zelus's 1; hits for 0 → crumple | 87 · 100 · 11 | 100 · 100 · **4** _crumple_ | 100 · 100 · 0 · M 0 |  |
| 8 | Zeus | `u+2` | Hits for 29 (conversion ×2.25 on crumple) → soft knockdown | 87 · 100 · 11 | **71** · 100 · 4 _downed_ | 100 · 100 · 0 · M 0 |  |
| 9 | Zelus | `quick-rise` | — | 87 · 100 · 11 | 71 · 100 · 4 | 100 · 100 · 0 · M 0 |  |
| 10 | Zeus | `1` | Hits for 5 | 87 · 100 · 11 | **66** · 100 · 4 | 100 · 100 · 0 · M 0 |  |
| 11 | Zeus | `1` | Hits for 5 | 87 · 100 · 11 | **61** · 100 · 4 | 100 · 100 · 0 · M 0 |  |
| 12 | Zeus | `u+2` | Pending (15f), resolved later | 87 · 100 · 11 | 61 · 100 · 4 | 100 · 100 · 0 · M 0 | The frame trap at +5 |
| 13 | Zeus | — | U+2 whiffs | 87 · 100 · **19** | 61 · 100 · 4 | 100 · 100 · 0 · M 0 | Zelus's b+1 steps back from −5: u+2 whiffs (actor is Zeus here: the row settles his u+2) |
| 14 | Zelus | `b+1` | Stores Zeus's u+2; hits for 7 | **80** · 100 · 19 | 61 · 100 · 4 | 100 · 100 · 0 · M 0 | Lands in u+2's recovery: stores u+2 |
| 15 | Zelus | `walk back` | — | 80 · 100 · 19 | 61 · 100 · 4 | 100 · 100 · 0 · M 0 |  |
| 16 | Zeus | `walk in` | — | 80 · 100 · 19 | 61 · 100 · 4 | 100 · 100 · 0 · M 0 |  |
| 17 | Zelus | `R1` | Μίμησις plays back Zeus u+2; hits for 13 → crumple | **67** · 100 · 19 _crumple_ | 61 · 100 · 4 | 100 · 100 · 0 · M 0 | Μίμησις: Zeus's u+2 in gold |
| 18 | Zelus | `f+2` | Hits for 31 (conversion ×2.25 on crumple) → soft knockdown | **36** · 100 · 19 _downed_ | 61 · 100 · 4 | 100 · 100 · 0 · M 0 |  |
| 19 | Zeus | `quick-rise` | — | 36 · 100 · 19 | 61 · 100 · 4 | 100 · 100 · 0 · M 0 |  |
| 20 | Zelus | `f+1` | Blocked | 36 · **95** · 19 | 61 · 100 · **8** | 100 · 100 · 0 · M 0 |  |
| 21 | Zeus | `1+2` | Hits for 22 → soft knockdown | 36 · 95 · 19 | **39** · 100 · 8 _downed_ | 100 · 100 · 0 · M 0 |  |
| 22 | Zelus | `quick-rise` | — | 36 · 95 · 19 | 39 · 100 · 8 | 100 · 100 · 0 · M 0 |  |
| 23 | Zeus | `1` | Blocked | 36 · 95 · **23** | 39 · **96** · 8 | 100 · 100 · 0 · M 0 |  |
| 24 | Zelus | `walk back` | Zeus: exhaustion 0; Zelus: exhaustion 0 | 36 · 95 · **0** | 39 · 96 · **0** | 100 · 100 · 0 · M 0 |  |

### 2 · Ignition — the Sky Step

Start: Zeus: Tier 0 · 36 HP · 95 guard · 0 Exh · Zelus: Tier 2 · 39 HP · 96 guard · 0 Exh · Bia: Tier 2 · 100 HP · 100 guard · 0 Exh · M 0  
Arena: Section site: layer 1, 0/3 cracks

| # | Who | Input | Result | Zeus<br><sub>HP · Guard · Exh</sub> | Zelus<br><sub>HP · Guard · Exh</sub> | Bia<br><sub>HP · Guard · Exh</sub> | Note |
| --- | --- | --- | --- | --- | --- | --- | --- |
| 25 | Zeus | `walk in` | — | 36 · 95 · 0 | 39 · 96 · 0 | 100 · 100 · 0 · M 0 |  |
| 26 | Zelus | `f+3` | Pending (14f), resolved later | 36 · 95 · 0 | 39 · 96 · 0 | 100 · 100 · 0 · M 0 | Ὁρμή, committed |
| 27a | — | — | Zeus → Tier 1 | 36 · 95 · 0 _Tier 1_ | 39 · 96 · 0 | 100 · 100 · 0 · M 0 |  |
| 27 | Zeus | `R1` | Sky Step; Zelus's f+3 whiffs | 36 · 95 · 0 | 39 · 96 · **8** | 100 · 100 · 0 · M 0 | Airborne from frame 6: Ὁρμή passes under |
| 28 | Zeus | `R1→1+2` | Hits for 30 | 36 · 95 · 0 | **9** · 96 · 8 | 100 · 100 · 0 · M 0 | A state and a throw: Μίμησις can't keep either |
| 29 | Zelus | `quick-rise` | — | 36 · 95 · 0 | 9 · 96 · 8 | 100 · 100 · 0 · M 0 |  |
| 30 | Zeus | `4` | Jumps | 36 · 95 · 0 | 9 · 96 · 8 | 100 · 100 · 0 · M 0 | Jump |
| 31 | Zelus | `R1` | Μίμησις plays back Zeus u+2; pending (17f), resolved later | 36 · 95 · 0 | 9 · 96 · 8 | 100 · 100 · 0 · M 0 | Gold u+2, timed for the landing |
| 32 | Zeus | `R1` | Sky Step; Zelus's R1 whiffs | 36 · 95 · 0 | 9 · 96 · **16** | 100 · 100 · 0 · M 0 | A Sky Step from the jump: no landing |
| 33 | Zeus | `R1→d+2` | Hits for 16; Zelus is bodiless; section site cracks → hard knockdown | 36 · 95 · 0 | **0** · 96 · 16 _bodiless_ | 100 · 100 · 0 · M 0 | Crack 1 of 3. Death |

Arena after: Section site: layer 1, 1/3 cracks

### 3 · The Return

Start: Zeus: Tier 1 · 36 HP · 95 guard · 0 Exh · Zelus: Tier 2 · 0 HP · 96 guard · 16 Exh · Bia: Tier 2 · 100 HP · 100 guard · 0 Exh · M 0  
Arena: Section site: layer 1, 1/3 cracks

| # | Who | Input | Result | Zeus<br><sub>HP · Guard · Exh</sub> | Zelus<br><sub>HP · Guard · Exh</sub> | Bia<br><sub>HP · Guard · Exh</sub> | Note |
| --- | --- | --- | --- | --- | --- | --- | --- |
| 34 | Zelus | `R1` | Zelus respawns at 100 | 36 · 95 · 0 | **100** · **100** · **0** | 100 · 100 · 0 · M 0 | Respawn |
| 35 | — | — | — | 36 · 95 · 0 | 100 · 100 · 0 | 100 · 100 · 0 · M 0 | Full reset. The slot carries over: Zeus's u+2 |

### 4 · The Blindside

Start: Zeus: Tier 1 · 36 HP · 95 guard · 0 Exh · Zelus: Tier 2 · 100 HP · 100 guard · 0 Exh · Bia: Tier 2 · 100 HP · 100 guard · 0 Exh · M 0  
Arena: Section site: layer 1, 1/3 cracks

| # | Who | Input | Result | Zeus<br><sub>HP · Guard · Exh</sub> | Zelus<br><sub>HP · Guard · Exh</sub> | Bia<br><sub>HP · Guard · Exh</sub> | Note |
| --- | --- | --- | --- | --- | --- | --- | --- |
| 36 | Zelus | `walk in` | — | 36 · 95 · 0 | 100 · 100 · 0 | 100 · 100 · 0 · M 0 |  |
| 37 | Bia | `u+2` | Hits for 16; section site cracks → ground bounce | 36 · 95 · 0 | **84** · 100 · 0 _ground bounce_ | 100 · 100 · 0 · M **1** | From behind. Friendly fire. Crack 2 of 3 |
| 38 | Bia | `walk in` | — | 36 · 95 · 0 | 84 · 100 · 0 _ground bounce_ | 100 · 100 · 0 · M 1 |  |

Arena after: Section site: layer 1, 2/3 cracks

