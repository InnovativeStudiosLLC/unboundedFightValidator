# Unbounded fight validator

Checks that a choreographed Unbounded fight is mechanically legal: every input exists in the character's kit at their tier, every requirement and cost is met, the arena state stays consistent, and the resource ledgers the choreography claims match what the rules compute. Private tool.

```sh
npm install                # dev only: typescript + @types/node for the type-check
npm test                   # node --test
npm run typecheck
node src/cli.ts fixtures/fights/zeus-vs-bia.json            # report + round-by-round ledgers
node src/cli.ts fixtures/fights/zeus-vs-bia.json --md reports/zeus-vs-bia.md   # readable Markdown report
npm run report                                               # Markdown report for every fight in fixtures/fights
node src/cli.ts fixtures/fights/zeus-vs-bia.json --json     # machine-readable
```

Node ≥ 22.18 runs the TypeScript directly (type stripping). There's no build step and no runtime dependencies.

- `SCHEMA.md`: kit, fight and rules formats, and the report codes
- `RETURN.md`: how Notion maps to the schema, what the real fight showed, and Notion gaps
- `src/engine.ts`: the validator
- `fixtures/`: universal rules; Zeus, Bia, Kronus and Wraith kits; three fights from Notion (Zeus vs. Kronus as a DRAFT from prose, Zeus vs. Wraiths, Zeus vs. Bia)
- `reports/`: generated Markdown reports, one per fight (`npm run report`)
