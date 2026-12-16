import { readFileSync } from "node:fs";
import { resolve } from "node:path";
import { validateFight } from "../src/engine.ts";
import type { Arena, Fight, Kit, Report, Round, Rules, Step } from "../src/types.ts";

const root = resolve(import.meta.dirname, "..");
const json = <T>(p: string): T => JSON.parse(readFileSync(resolve(root, p), "utf8")) as T;

export const rules = (): Rules => json<Rules>("fixtures/rules/universal.json");
export const zeus = (): Kit => json<Kit>("fixtures/kits/zeus.json");
export const bia = (): Kit => json<Kit>("fixtures/kits/bia.json");

export interface MiniOpts {
  zeusTier?: number;
  biaTier?: number;
  zeusKit?: Kit;
  start?: { zeus?: Partial<Fight["fighters"][0]["start"]>; bia?: Partial<Fight["fighters"][0]["start"]> };
  arena?: Partial<Arena>;
  rounds?: Round[];
}

/** A Zeus vs. Bia fight built from the real kits, with only the steps a test needs. */
export function run(steps: Step[], o: MiniOpts = {}): Report {
  const fight: Fight = {
    schemaVersion: 1, id: "test", title: "test", status: "test", roundMode: "phases",
    fighters: [
      { id: "zeus", kit: o.zeusKit ?? zeus(), tier: o.zeusTier ?? 1, start: { health: 100, guard: 100, exhaustion: 0, ...o.start?.zeus } },
      { id: "bia", kit: bia(), tier: o.biaTier ?? 2, start: { health: 100, guard: 100, exhaustion: 0, ...o.start?.bia } },
    ],
    arena: { strata: [{ layer: 1, crackLimit: 3 }, { layer: 2, crackLimit: 2 }], sections: { A: { layer: 1, cracks: 0 } }, walls: {}, ...o.arena },
    rounds: o.rounds ?? [{ name: "Test", steps }],
  };
  const kits = { zeus: fight.fighters[0].kit as Kit, bia: fight.fighters[1].kit as Kit };
  return validateFight(fight, rules(), kits);
}

export const codes = (r: Report) => r.errors.map(e => e.code);
