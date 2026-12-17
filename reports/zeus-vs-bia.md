# Zeus vs. Bia (the hold)

Fight Ledger No. 6 · Outcome: Stall / Delay · [Notion](https://app.notion.com/p/3d90596e1aaa81258b40c6e642618302) · Checked 2026-12-16

> **❌ Not legal yet: 4 beats break the rules.** Frame advantage (4).
> Everything else checks out, including arena state (sections, cracks, walls) and ledger claims (health, guard, exhaustion, resources, stacks).

| Check | Result |
| --- | --- |
| Every input exists in the kit | ✅ |
| Tier, requirements, Sky Step limit, throws, interrupts, KOs | ✅ |
| Resource costs | ✅ |
| Arena state (sections, cracks, walls) | ✅ |
| Startup and landing frames | ✅ |
| Frame advantage | ❌ 4 |
| Ledger claims (health, guard, Exhaustion, resources, stacks) | ✅ |
| Follow-ups fit their windows | ✅ |
| Every attack resolves | ✅ |

## Problems

| Beat | Phase | Problem |
| --- | --- | --- |
| #23 Bia `1` | The Pit | Bia claimed −2, computed −4 — Winded adds +2f recovery, which the claim leaves out |
| #25 Bia `1+2` | The Pit | Bia claimed to act at −4, computed −6 |
| #30 Bia `u+1` | The Pit | Bia claimed +3, computed +1 — Spent adds +2f recovery, which the claim leaves out |
| #31 Bia `1` | The Pit | Bia claimed −2, computed −4 — Spent adds +2f recovery, which the claim leaves out |

## Open rules

Not errors. The rules don't define these yet, so the validator can't check them.

- **Whole fight**: Bia's momentum decays after 120f without contact, but steps carry no frame timing, so decay isn't checked.
- **Whole fight**: Exhaustion rest (60f idle, then −10%/s) isn't checked: steps carry no frame timing.
- **Whole fight**: Guard regeneration rate is undefined (Winded halves it). The validator assumes no regen.
- **#19 Zeus `Rebound`**: Zeus Rebound has no frame values defined.
- **#26 Zeus `1`**: The Exhaustion cost of an attack that gets interrupted is undefined (treated as none).
- **#33 Bia `1+2`**: Wall splat after a carry (1.5 widths): the range gate for converting is undefined, so whether Bia can reach isn't checked.

## Start → end

| Fighter | Start | End |
| --- | --- | --- |
| Zeus | Tier 1 · 36 HP · 95 guard · 0 Exh | Tier 1 · 8 HP · 46 guard · 0 Exh |
| Bia | Tier 2 · 100 HP · 100 guard · 0 Exh · M 1 | Tier 2 · 14 HP · 100 guard · 95 Exh · M 1 · Spent |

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
| 8 | Zeus | `u+2` | Hits for 13 → crumple | 36 · 77 · 0 | **60** · 100 · 16 · M 1 _crumple_ | Whiff punish. Crumple |
| 9 | Zeus | `2` | Hits for 27 (conversion ×2.25 on crumple) → soft knockdown | 36 · 77 · 0 | **33** · 100 · 16 · M 1 _downed_ |  |

### 2 · The Floor

Start: Zeus: Tier 1 · 36 HP · 77 guard · 0 Exh · Bia: Tier 2 · 33 HP · 100 guard · 16 Exh · M 1  
Arena: Section A: layer 1, 2/3 cracks

| # | Who | Input | Result | Zeus<br><sub>HP · Guard · Exh</sub> | Bia<br><sub>HP · Guard · Exh</sub> | Note |
| --- | --- | --- | --- | --- | --- | --- |
| 10 | Bia | `quick-rise` | — | 36 · 77 · 0 | 33 · 100 · 16 · M 1 |  |
| 11 | Bia | `dash, f+3` | Blocked | 36 · **59** · 0 | 33 · 100 · **23** · M 1 |  |
| 12 | Zeus | `walk back` | — | 36 · 59 · 0 | 33 · 100 · 23 · M 1 | Doesn't take the +6 throw |
| 13 | Bia | `dash, f+3` | Perfect Guarded | 36 · 59 · 0 | 33 · 100 · **30** · M **0** |  |
| 14 | Bia | `f+3` | Blocked | 36 · **41** · 0 | 33 · 100 · **34** · M 0 |  |
| 15 | Bia | `f+3` | Blocked | 36 · **23** · 0 | 33 · 100 · **38** · M 0 |  |
| 16 | Bia | `dash, f+3` | Pending (16f), resolved later | 36 · 23 · 0 | 33 · 100 · **41** · M 0 |  |
| 17 | Zeus | `R1` | Sky Step; Bia's f+3 whiffs | 36 · 23 · 0 | 33 · 100 · **49** · M 0 | Sky Step. The palm passes under him |
| 18 | Zeus | `R1→f+2` | Hits for 14; section A craters → ground bounce; Rebound available | 36 · 23 · 0 | **19** · 100 · 49 · M 0 _ground bounce_ | Crack 3 of 3. The crater opens |
| 19 | Zeus | `Rebound` | — | 36 · 23 · 0 | 19 · 100 · 49 · M 0 _ground bounce_ | Takes neither the conversion nor the exit. Drops into the pit |

Arena after: Section A: crater, layer-2 floor at 0/2 cracks · Wall A-lip: intact

### 3 · The Pit

Start: Zeus: Tier 1 · 36 HP · 23 guard · 0 Exh · Bia: Tier 2 · 19 HP · 100 guard · 49 Exh · M 0  
Arena: Section A: crater, layer-2 floor at 0/2 cracks · Wall A-lip: intact

| # | Who | Input | Result | Zeus<br><sub>HP · Guard · Exh</sub> | Bia<br><sub>HP · Guard · Exh</sub> | Note |
| --- | --- | --- | --- | --- | --- | --- |
| 20 | Bia | `rise, dash` | — | 36 · 23 · 0 | 19 · 100 · **52** · M 0 _now Winded_ |  |
| 21 | Bia | `f+2` | Whiffs | 36 · 23 · 0 | 19 · 100 · **60** · M 0 | Zeus sidesteps |
| 22 | Zeus | — | — | 36 · 23 · 0 | 19 · 100 · 60 · M 0 | Doesn't punish |
| ❌ 23 | Bia | `1` | Blocked | 36 · **19** · 0 | 19 · 100 · **64** · M 0 |  |
| 24 | Bia | `R1` | Perfect Guarded | 36 · 19 · 0 | 19 · 100 · **68** · M 0 |  |
| ❌ 25 | Bia | `1+2` | Pending (12f), resolved later | 36 · 19 · 0 | 19 · 100 · 68 · M 0 |  |
| 26 | Zeus | `1` | Interrupts Bia's 1+2; hits for 5 | 36 · 19 · 0 | **14** · 100 · 68 · M 0 |  |
| 27 | Bia | `u+2` | Whiffs | 36 · 19 · 0 | 14 · 100 · **76** · M 0 _now Spent_ | Sidestep |
| 28 | Bia | `f+1` | Blocked | 36 · **13** · 0 | 14 · 100 · **80** · M 0 |  |
| 29 | Bia | `f+3` | Blocked; guard break → stagger, guard refills to 50 | 36 · **50** · 0 _stagger_ | 14 · 100 · **84** · M 0 | Guard break → stagger |
| ❌ 30 | Bia | `u+1` | Hits for 8 | **28** · 50 · 0 | 14 · 100 · 84 · M **1** | Her 2 (22f while Spent) doesn't fit the stagger |
| ❌ 31 | Bia | `1` | Blocked | 28 · **46** · 0 | 14 · 100 · **88** · M 1 |  |
| 32 | Zeus | `guard` | — | 28 · 46 · 0 | 14 · 100 · 88 · M 1 |  |
| 33 | Bia | `1+2` | Hits for 20 → wall splat | **8** · 46 · 0 _wall splat_ | 14 · 100 · 88 · M **2** | Throws beat holding. Carried 1.5 widths into the lip |
| 34 | Bia | `dash` | — | 8 · 46 · 0 _wall splat_ | 14 · 100 · **91** · M 2 | Spent dashes are shorter. Out of range. No conversion |
| 35 | Zeus | `recover` | — | 8 · 46 · 0 | 14 · 100 · 91 · M 2 |  |
| 36 | Bia | `R1` | Pending (16f), resolved later | 8 · 46 · 0 | 14 · 100 · 91 · M 2 |  |
| 37 | Zeus | `guard` | Perfect Guards Bia's R1 | 8 · 46 · 0 | 14 · 100 · **95** · M **1** |  |

Arena after: Section A: crater, layer-2 floor at 0/2 cracks · Wall A-lip: used once (next splat breaks it)

_Kratos and Nike arrive. The fight stops._

