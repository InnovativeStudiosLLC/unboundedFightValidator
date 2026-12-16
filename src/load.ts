import { readFileSync } from "node:fs";
import { dirname, resolve } from "node:path";
import type { Fight, Kit, Rules } from "./types.ts";

export interface Loaded { fight: Fight; rules: Rules; kits: Record<string, Kit> }

const readJson = <T>(path: string): T => JSON.parse(readFileSync(path, "utf8")) as T;

/** Loads a fight file plus the kits and rules it points at (paths relative to the fight file). */
export function loadFight(fightPath: string, rulesOverride?: string): Loaded {
  const fight = readJson<Fight>(fightPath);
  const base = dirname(resolve(fightPath));
  return resolveFight(fight, base, rulesOverride);
}

export function resolveFight(fight: Fight, base: string, rulesOverride?: string): Loaded {
  const rulesRef = rulesOverride ?? fight.rules;
  if (!rulesRef) throw new Error(`Fight "${fight.id}" doesn't name a rules file.`);
  const rules = typeof rulesRef === "string" ? readJson<Rules>(resolve(base, rulesRef)) : rulesRef;
  const kits: Record<string, Kit> = {};
  for (const f of fight.fighters) {
    const kit = typeof f.kit === "string" ? readJson<Kit>(resolve(base, f.kit)) : f.kit;
    if (!Array.isArray(kit.moves)) throw new Error(`Kit for "${f.id}" has no moves array.`);
    kits[f.id] = kit;
  }
  return { fight, rules, kits };
}
