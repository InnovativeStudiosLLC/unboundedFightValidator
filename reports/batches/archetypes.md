# archetypes

Run 2026-12-21: `fight-validate archetypes --seeds 3000`

```text
Archetype fit: each kit played as each archetype against the other 4 kits on "baseline", 3000 seeds each (12000 fights a cell). Win rate, pooled over opponents.

1. Profile fit: does each kit play best as its own archetype?  (* best, [ ] intended)

  kit          brawler  fundamentalist  grappler  trickster  whiff-punisher     zoner
  zeus:1        64.0            56.1      66.5       68.2*          [47.7 ]    64.8  
  bia:2        [22.1 ]          30.3      27.2       22.4            16.2      30.8* 
  leonidas:2    35.7           [41.3 ]    36.0       57.0            69.7*     61.9  
  zelus:2       46.6            73.7      56.2       71.5           [85.7*]    77.3  
  kronus:2      82.4*           80.9     [82.4 ]     75.4            59.1      82.2  

  zeus: MISS. Intended whiff-punisher is #6 of 6, 20.5 points behind trickster (secondary fundamentalist 56.1%)
  bia: MISS. Intended brawler is #5 of 6, 8.8 points behind zoner
  leonidas: MISS. Intended fundamentalist is #4 of 6, 28.4 points behind whiff-punisher (secondary whiff-punisher 69.7%)
  zelus: FITS. Best as whiff-punisher, its own archetype
  kronus: fits (within noise). Intended grappler is #2, 0.0 points behind brawler

2. Kit fit: played as each archetype, which kit wins most? A kit built for the archetype should top its column.

  brawler         kronus 82.4, zeus 64.0, zelus 46.6, leonidas 35.7, [bia 22.1]
  fundamentalist  kronus 80.9, zelus 73.7, zeus 56.1, [leonidas 41.3], bia 30.3
  grappler        [kronus 82.4], zeus 66.5, zelus 56.2, leonidas 36.0, bia 27.2
  trickster       kronus 75.4, zelus 71.5, zeus 68.2, leonidas 57.0, bia 22.4
  whiff-punisher  [zelus 85.7], leonidas 69.7, kronus 59.1, [zeus 47.7], bia 16.2
  zoner           kronus 82.2, zelus 77.3, zeus 64.8, leonidas 61.9, bia 30.8

3 kit(s) play better as another archetype. illegal 25, stalled 0
```
