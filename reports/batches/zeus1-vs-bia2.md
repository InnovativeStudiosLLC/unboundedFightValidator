# zeus1-vs-bia2

Run 2026-12-21: `fight-validate batch --matchup zeus:1 bia:2 --seeds 10000`

```text
zeus (zeus:1) vs. bia (bia:2), seeds 1–10000, 3600f time-out

  zeus     wins  76.7%  (95% CI 75.9–77.5%)  KO 7670, time-out 0, avg health left on a win 57.1, avg damage dealt 90.1
  bia      wins  23.3%  (95% CI 22.5–24.1%)  KO 2330, time-out 0, avg health left on a win 42.6, avg damage dealt 56.2
  draws 0, stalled 0, illegal 0

  Length: avg 1326f (22.1 s), min 305f, max 3278f; avg 46.6 steps

  zeus inputs (243722): walk in 20.0%; sidestep 12.8%; d+2 11.5%; 1 7.5%; f+2 5.8%; 1+2 5.6%; b+1 5.4%; 2 5.3%; u+2 4.4%; back dash 3.7%; rise 2.7%; f+1 2.4%; …
  bia inputs (222729): walk in 41.1%; 1+2 8.5%; 2 7.2%; d+2 5.2%; 1 5.0%; rise 4.0%; f+2 3.7%; dash 3.4%; f+1 3.0%; f+3 2.9%; u+2 2.8%; quick-rise 2.2%; …

  zeus damage by move (900773 in all):
    input              share   hits  per hit    uses  hit rate
    d+2                43.6%  16959     23.1   28005     60.6%
    1+2                24.3%  11079     19.8   13585     81.6%
    2                   7.0%   5527     11.5   12859     43.0%
    u+2                 6.4%   4661     12.3   10799     43.2%
    1                   5.8%  11253      4.6   18257     61.6%
    f+2                 2.9%   1980     13.3   14164     14.0%
    dash, 1+2           2.7%   1180     20.6    1480     79.7%
    b+2                 2.3%   2147      9.6    5456     39.4%
    f+1                 1.7%   2368      6.4    5773     41.0%
    d+1                 1.5%   3054      4.5    5652     54.0%
    …

  bia damage by move (562320 in all):
    input              share   hits  per hit    uses  hit rate
    1+2                33.4%   9685     19.4   19023     50.9%
    2                  18.2%   4842     21.2   15941     30.4%
    —                 6.8%   2237     17.1    2237    100.0%
    1                   6.8%   6373      6.0   11033     57.8%
    f+2                 4.7%   1903     14.0    8130     23.4%
    d+2                 4.6%   1636     15.6   11545     14.2%
    f+1                 4.3%   2732      8.9    6749     40.5%
    u+2                 4.3%   1532     15.9    6340     24.2%
    f+3                 4.3%   1736     13.9    6374     27.2%
    dash, 2             3.9%    622     35.1     622    100.0%
    …

PROVISIONAL AI DEFAULTS USED
  422080× ai.read: intent mix moves toward the counter to the opponent's observed choices (payoffs are a guess)
  44012× ai.oki: Tekken-style wake-up guess (stay down, rolls, rise) against ground hit, meaty, throw or wait
  10635× throwBreak: break frame sets advantage (12 = 0/0), the button must match
  10776× ai.sidestep: every attack is linear; a sidestep evades one that lands after the burst clears its path
  3507× ai.backdash: an attack landing before the back dash leaves its reach catches it mid-dash
  2276× ai.armour: a strike landing in the armour frames is absorbed; the armoured move lands
  2418× ai.parry: the strike lands after the parry's catch window
  1532× ai.floor: no positions, so a ground bounce cracks the least-cracked section
  324× ai.tie: same-frame landings that can't clash: parry beats strike, strike beats throw
  493× ai.evasive: a strike landing in the evasive frames whiffs; the evasive move lands
  113× ai.parry: a strike slower than reaction time + parry startup is timed and caught (reactionFrames, as for throw breaks)
```
