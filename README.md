# Unbounded rules core

The deterministic rules engine for every Unbounded game: standard C++20, integer and fixed-point only, with no platform APIs and no global state. It validates choreographed fights and runs them forward. Validation checks that every input exists in the character's kit at their tier, that every requirement and cost is met, that the arena state stays consistent, and that the resource ledgers the choreography claims match what the rules compute. Run forward (Phase 2) computes the same ledger from the inputs alone, and the beat clock applies the time-based rules: Exhaustion rest, guard regen, Momentum decay, state drains and Collapse. Phase 3 lets fighters pick their own moves, and Phase 4 plays a matchup over thousands of seeds for balance numbers.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug   # Debug = ASan + UBSan on
cmake --build build -j
ctest --test-dir build --output-on-failure     # Catch2 suite, golden reports, "no floats in the core" check

build/fight-validate fixtures/fights/zeus-vs-bia.json                 # report + round-by-round ledgers
build/fight-validate fixtures/fights/zeus-vs-bia.json --json          # machine-readable
build/fight-validate fixtures/fights/zeus-vs-bia.json --md reports/choreography/zeus-vs-bia.md
build/fight-validate fixtures/fights/zeus-vs-bia.json --clock         # check claims against the timed ledger
build/fight-sim fixtures/fights/zeus-vs-bia.json                      # ignore claims, clock on: the ledger from inputs alone
build/fight-sim fixtures/fights/zeus-vs-bia.json --untimed            # ignore claims, no clock
build/movement-report fixtures/rules/universal.json fixtures/kits/*.json  # derived movement per character
build/fight-play --matchup zeus:1 bia:2 --seed 42                     # Phase 3: one AI fight, with its ledger
```

For balance runs, use a Release build (no sanitizers, about 0.14 ms a fight, roughly 1000× faster than Debug):

```sh
cmake -S . -B build-rel -DCMAKE_BUILD_TYPE=Release && cmake --build build-rel -j
build-rel/fight-batch --matchup zeus:1 bia:2 --seeds 10000            # win rates with 95% intervals, endings, length, inputs
build-rel/fight-batch --matchup zeus:1 bia:2 --seeds 10000 --json     # totals only, no timing: same seeds, same bytes
build-rel/fight-batch --matchup zeus:1 bia:2 --seeds 2000 --sweep bia.movement.ratings.sidestep=2,5,8   # win rate per value
build-rel/fight-batch --matchup zeus:1 bia:2 --set bia.profile.neutral.walk=30                         # one change, one run
build-rel/fight-archetypes --seeds 3000                               # every roster kit × every archetype profile: does each kit play best as its own archetype?
build-rel/fight-batch --matchup bia:2@brawler zeus:1@baseline --seeds 2000   # one kit played with an archetype profile
```

`fight-validate` also runs the batch commands and saves the result to `reports/batches/`, one file per matchup, so a rerun replaces it and git shows what moved:

```sh
build-rel/fight-validate batch --matchup zeus:1 bia:2 --seeds 10000   # reports/batches/zeus1-vs-bia2.md
build-rel/fight-validate archetypes --seeds 3000                      # reports/batches/archetypes.md
```

Exit code 0 = pass, 1 = illegal steps found, 2 = bad input.

The C++ engine replaced a TypeScript validator in December 2026. It was proven byte-identical to the TypeScript output (JSON, text and Markdown reports on every fixture) before the TypeScript was deleted. The `golden_*` ctest cases pin each fight's `--json` report by SHA-256. `sim_golden_*` pin `fight-sim --json` the same way, and `batch_golden_*` pins `fight-batch --json` totals for 200 seeds, so any change that moves a balance number shows up. If a deliberate rules change alters a report, check the diff and update the hash in `CMakeLists.txt`.

## Layout

| Path | What |
| --- | --- |
| `core/` | The rules library: typed structs in, report out. No JSON, no I/O, no `float`/`double` (a CMake test enforces this). Fractions such as 2.25× or 1.5 widths are fixed-point at 1/10000. `movement` derives each character's movement from baselines × lever ratings (two accelerations: burst and sustained). `space` holds maps, positions and the per-cell floor |
| `io/` | The JSON boundary (nlohmann/json): loading fights, kits and rules, and writing the JSON, text and Markdown reports |
| `cli/` | `fight-validate`, `fight-sim` (the same program, claims off and clock on by default), `fight-play` (one AI fight), `fight-batch` (many seeds, threaded), `movement-report` |
| `tests/` | Catch2. Ports of the original TypeScript tests, plus fixed-point, determinism and rule-decision tests |
| `tools/` | Golden-report and no-floats checks (run by ctest) |
| `fixtures/` | AI profiles (`profiles/`); universal rules (including the provisional `space` baselines); Zeus, Bia, Kronus and Wraith kits; four map drafts (Greek Arena, the labour site, the ruined Parthenon, the Ashen Valley); five fights from Notion (Zeus vs. Kronus is choreographed in the sim and pinned on `--clock`; the crown fight and Zeus vs. Zelus are encoded from their approved tables) |
| `reports/` | Generated Markdown: `choreography/` has one report per choreographed fight, `batches/` one per AI batch run |
| `fixtures/profiles/archetypes/` | Archetype profiles that weight move roles, so they play any kit; `fixtures/roster.json` lists the kits in archetype runs (`SCHEMA.md` §3f) |
| `third_party/` | Vendored single headers: nlohmann/json 3.11.3, Catch2 2.13.10 |
| `SCHEMA.md` | Kit, fight and rules formats, and the report codes |
| `RETURN.md` | How Notion maps to the schema, what the fights showed, and Notion gaps |

The loader rejects a fraction anywhere the core needs a whole number (exit 2). The TypeScript accepted one silently.
