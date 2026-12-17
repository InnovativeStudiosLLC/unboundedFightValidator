import type {
  Arena, Fight, FighterClaim, FighterSnapshot, FightEvent, Issue, IssueCode, Kit, LedgerRow, Move, Outcome,
  Report, Requirement, ResourceDef, ResourceEvent, Round, Rules, Stage, Step,
} from "./types.ts";

interface Vuln { state: string; window: number | null; convertible: boolean; rangeGated?: boolean }

interface F {
  id: string;
  name: string;
  group: string;
  kit: Kit;
  resDefs: Record<string, ResourceDef>;
  tier: number;
  tierUp?: { resource: string; at: number; tier: number };
  health: number;
  guard: number;
  exhaustion: number;
  res: Record<string, number>;
  conditions: Set<string>;
  inStates: Set<string>;
  /** Stacks inflicted on this fighter: key → { stacks, by } */
  stacks: Record<string, { n: number; by: string }>;
  hits: { normal: number; conversion: number };
  vulnerable: Vuln | null;
  adv: number | null;
  airborne: boolean;
  airUsed: boolean;
  landingDue: number | null;
  rebound: boolean;
  guarding: boolean;
  bodiless: boolean;
  ko: boolean;
  koAt: string | null;
  last: { input: string; outcome: Outcome | null } | null;
  lastPG: boolean;
}

interface Attack {
  attacker: F;
  target: F;
  move: Move;
  token: string;
  startup: number | null;
  recoveryPenalty: number;
  advAtStart: number | null;
  wasVulnerable: Vuln | null;
  step: Step;
}

interface Loc { round: number; roundName: string; step?: number | string; actor?: string; input?: string; inferred?: boolean }

const STAGE_CONDITIONS = new Set(["Winded", "Spent", "Collapse"]);

export function validateFight(fight: Fight, rules: Rules, kits: Record<string, Kit>): Report {
  const errors: Issue[] = [];
  const warnings: Issue[] = [];
  const warnedOnce = new Set<string>();
  const arena: Arena = structuredClone(fight.arena);
  arena.walls ??= {};

  const issue = (severity: "error" | "warning", code: IssueCode, loc: Loc, message: string) => {
    (severity === "error" ? errors : warnings).push({ severity, code, ...loc, message });
  };
  const koReported = new Set<string>();
  const warnOnce = (key: string, code: IssueCode, loc: Loc, message: string) => {
    if (warnedOnce.has(key)) return;
    warnedOnce.add(key);
    issue("warning", code, loc, message);
  };

  // ---------- fighters ----------
  const fighters: Record<string, F> = {};
  for (const entry of fight.fighters) {
    const kit = kits[entry.id];
    const ids = entry.count ? Array.from({ length: entry.count }, (_, i) => `${entry.id}${i + 1}`) : [entry.id];
    for (const id of ids) {
      const resDefs = { ...(kit.resources ?? {}), ...(entry.resources ?? {}) };
      const res: Record<string, number> = {};
      for (const [rid, def] of Object.entries(resDefs)) res[rid] = entry.start.resources?.[rid] ?? def.start ?? 0;
      const f: F = {
        id, name: entry.count ? id : entry.name ?? kit.character, group: entry.group ?? id, kit, resDefs,
        tier: entry.tier, tierUp: entry.tierUp,
        health: entry.start.health, guard: entry.start.guard, exhaustion: entry.start.exhaustion,
        res, conditions: new Set(entry.start.conditions ?? []), inStates: new Set(), stacks: {}, hits: { normal: 0, conversion: 0 },
        vulnerable: null, adv: null, airborne: false, airUsed: false, landingDue: null, rebound: false,
        guarding: false, bodiless: false, ko: false, koAt: null, last: null, lastPG: false,
      };
      fighters[id] = f;
      updateStage(f);
    }
  }
  const all = () => Object.values(fighters);

  const fightLoc: Loc = { round: 0, roundName: "fight" };
  const seenKits = new Set<string>();
  for (const f of all()) {
    if (seenKits.has(f.kit.id)) continue;
    seenKits.add(f.kit.id);
    for (const [rid, def] of Object.entries(f.resDefs)) {
      if (def.decay) issue("warning", "UNTIMED", fightLoc,
        `${f.kit.character}'s ${rid} decays after ${def.decay.afterFrames}f without contact, but steps carry no frame timing, so decay isn't checked.`);
    }
    for (const st of Object.values(f.kit.states ?? {})) {
      if (st.drainPerSecond) issue("warning", "UNTIMED", fightLoc,
        `${f.kit.character}'s ${st.name} drains ${st.drainPerSecond.amount} ${st.drainPerSecond.resource}/s, but steps carry no frame timing, so the drain isn't computed. ${st.drainPerSecond.resource} claims made while it's active are downgraded to warnings.`);
    }
  }
  issue("warning", "UNTIMED", fightLoc,
    `Exhaustion rest (${rules.exhaustion.restFrames}f idle, then −${rules.exhaustion.restDrainPerSecond}%/s) isn't checked: steps carry no frame timing.`);
  if (rules.guardRegenPerSecond == null) {
    issue("warning", "RULE_UNDEFINED", fightLoc, "Guard regeneration rate is undefined (Winded halves it). The validator assumes no regen.");
  }
  const groups = new Set(all().map(f => f.group));
  if (all().length > 2 && groups.size > 1) {
    issue("warning", "RULE_UNDEFINED", fightLoc,
      "All frame data is 1v1. There's no rule for how many attackers can be in startup at once, so overlapping attacks aren't checked against each other.");
  }

  // ---------- helpers ----------
  function stageOf(f: F): Stage {
    let s = rules.exhaustion.stages[0];
    for (const st of rules.exhaustion.stages) if (f.exhaustion >= st.min) s = st;
    return s;
  }
  function updateStage(f: F) {
    for (const c of STAGE_CONDITIONS) f.conditions.delete(c);
    let s = rules.exhaustion.stages[0];
    for (const st of rules.exhaustion.stages) if (f.exhaustion >= st.min) s = st;
    if (s.min > 0) f.conditions.add(s.name);
  }
  function addExh(f: F, amount: number) {
    f.exhaustion = Math.min(100, f.exhaustion + amount);
    updateStage(f);
  }
  function layerOf(f: F): number {
    let lv = 0;
    for (const l of f.kit.layers ?? []) if (f.tier >= l.minTier && (f.res[l.resource] ?? 0) >= l.threshold) lv = Math.max(lv, l.level);
    return lv;
  }
  function clampRes(f: F, rid: string) {
    const def = f.resDefs[rid];
    if (!def) return;
    if (def.min != null) f.res[rid] = Math.max(def.min, f.res[rid]);
    if (def.max != null) f.res[rid] = Math.min(def.max, f.res[rid]);
  }
  function resourceEvent(f: F, ev: ResourceEvent, loc: Loc) {
    for (const [rid, def] of Object.entries(f.resDefs)) {
      if (def.minTier != null && f.tier < def.minTier) continue;
      let d: number | undefined;
      for (const st of f.inStates) d ??= def.eventsInState?.[st]?.[ev];
      d ??= def.events?.[ev];
      if (d == null) {
        if (def.undefinedEvents?.includes(ev)) {
          warnOnce(`undef-${f.kit.id}-${rid}-${ev}`, "RULE_UNDEFINED", loc, `${f.kit.character}: how "${ev}" changes ${rid} is undefined (treated as no change).`);
        }
        continue;
      }
      f.res[rid] = (f.res[rid] ?? 0) + d;
      clampRes(f, rid);
    }
    checkTierUp(f, loc);
  }
  function checkTierUp(f: F, loc: Loc, result?: string[]) {
    if (f.tierUp && f.tier < f.tierUp.tier && (f.res[f.tierUp.resource] ?? 0) >= f.tierUp.at) {
      f.tier = f.tierUp.tier;
      pendingNotes.push(`${f.name} reaches Tier ${f.tier}`);
      void loc; void result;
    }
  }
  function opponentsOf(actor: F): F[] {
    return all().filter(f => f.group !== actor.group);
  }
  function targetsOf(actor: F, step: Step, loc: Loc): F[] {
    const named = step.targets ?? (step.target ? [step.target] : null);
    if (named) {
      const out: F[] = [];
      for (const t of named) {
        const f = fighters[t];
        if (!f) issue("error", "REQUIREMENT_UNMET", loc, `Target "${t}" isn't in this fight.`);
        else out.push(f);
      }
      return out;
    }
    const opp = opponentsOf(actor);
    if (opp.length === 1) return opp;
    const live = opp.filter(f => !f.ko);
    if (live.length === 1) return live;
    issue("error", "REQUIREMENT_UNMET", loc, `${actor.name} has ${opp.length} possible targets: the step needs a "target".`);
    return [];
  }
  function inflictedStartup(f: F): number {
    let add = 0;
    for (const [key, s] of Object.entries(f.stacks)) {
      const src = fighters[s.by];
      const inf = src?.kit.inflicts?.find(i => i.key === key);
      if (!inf) continue;
      const doubled = inf.doubledInState && src.inStates.has(inf.doubledInState) ? 2 : 1;
      add += s.n * inf.startupPerStack * doubled;
    }
    return add;
  }
  function startupOf(m: Move, f: F): { total: number | null; base: number | null; mods: string[] } {
    const s = m.startup;
    let base: number | null;
    if (s == null) base = null;
    else if (typeof s === "number") base = s;
    else base = (f.airborne ? s.air : s.ground) ?? s.ground ?? s.air ?? null;
    if (base == null) return { total: null, base: null, mods: [] };
    const mods: string[] = [];
    const st = stageOf(f).startup ?? 0;
    if (st) mods.push(`+${st}f ${stageOf(f).name}`);
    const inf = inflictedStartup(f);
    if (inf) mods.push(`+${inf}f ${Object.entries(f.stacks).map(([k, v]) => `${v.n} ${fighters[v.by]?.kit.inflicts?.find(i => i.key === k)?.label ?? k}`).join(", ")}`);
    return { total: base + st + inf, base, mods };
  }
  function reqFailure(r: Requirement, f: F): string | null {
    switch (r.type) {
      case "airborne": return f.airborne ? null : "must be airborne";
      case "bodiless": return f.bodiless ? null : "only from the bodiless state";
      case "afterHit":
        return f.last?.input === r.input && f.last.outcome === "hit" ? null : `only after ${r.input} hits`;
      case "afterPerfectGuard": return f.lastPG ? null : "only from a Perfect Guard";
      case "inState": return f.inStates.has(r.state) ? null : `only in ${f.kit.states?.[r.state]?.name ?? r.state}`;
      case "minResource":
        return (f.res[r.resource] ?? 0) >= r.amount ? null : `needs ${r.resource} ≥ ${r.amount} (has ${f.res[r.resource] ?? 0})`;
    }
  }
  function snapshot(f: F): FighterSnapshot {
    return {
      name: f.name, group: f.group !== f.id ? f.group : undefined, tier: f.tier, ko: f.ko, inStates: [...f.inStates],
      stacks: Object.fromEntries(Object.entries(f.stacks).map(([k, v]) => [k, v.n])),
      health: f.health, guard: f.guard, exhaustion: f.exhaustion,
      resources: Object.fromEntries(Object.entries(f.res).filter(([rid]) => (f.resDefs[rid]?.minTier ?? 0) <= f.tier)), layer: layerOf(f),
      conditions: [...f.conditions], state: f.ko ? (f.kit.koByHits?.label ?? "KO") : f.bodiless ? "bodiless" : f.vulnerable?.state ?? null, adv: f.adv,
    };
  }
  function arenaSummary(): string {
    const parts: string[] = [];
    for (const [id, s] of Object.entries(arena.sections)) {
      const lim = arena.strata.find(x => x.layer === s.layer)?.crackLimit ?? "?";
      parts.push(s.state === "crater"
        ? `Section ${id}: crater, layer-${s.layer} floor at ${s.cracks}/${lim} cracks`
        : `Section ${id}: layer ${s.layer}, ${s.cracks}/${lim} cracks`);
    }
    const wallWord = { intact: "intact", marked: "used once (next splat breaks it)", broken: "broken" } as const;
    for (const [id, w] of Object.entries(arena.walls)) parts.push(`Wall ${id}: ${wallWord[w.state]}`);
    return parts.join(" · ");
  }
  function koFighter(f: F, where: string) {
    f.ko = true;
    f.koAt = where;
    f.vulnerable = null;
  }

  // ---------- arena ----------
  function crack(sectionId: string | undefined, loc: Loc, why: string): "crack" | "crater" | null {
    if (!sectionId) {
      issue("error", "ARENA_CONTRADICTION", loc, `${why} needs a floor section (env.section), and none is named.`);
      return null;
    }
    const s = arena.sections[sectionId];
    if (!s) {
      issue("error", "ARENA_CONTRADICTION", loc, `${why} on floor section "${sectionId}", which doesn't exist in this arena.`);
      return null;
    }
    const limit = arena.strata.find(x => x.layer === s.layer)?.crackLimit;
    if (limit == null) {
      issue("error", "ARENA_CONTRADICTION", loc, `Section ${sectionId} is on layer ${s.layer}, which has no stratum defined.`);
      return null;
    }
    s.cracks += 1;
    if (s.cracks < limit) return "crack";
    const next = arena.strata.find(x => x.layer === s.layer + 1);
    if (!next) {
      issue("error", "ARENA_CONTRADICTION", loc, `Section ${sectionId} breaks through layer ${s.layer}, but no layer is defined below it.`);
      return null;
    }
    s.state = "crater";
    s.layer = next.layer;
    s.cracks = 0;
    const lips = Array.isArray(s.lip) ? s.lip : s.lip?.[String(s.layer)] ?? [`${sectionId}-lip`];
    for (const w of lips) arena.walls[w] ??= { state: "intact" };
    return "crater";
  }
  function wallHit(wallId: string, loc: Loc): "splat" | "break" | null {
    const w = arena.walls[wallId];
    if (!w) {
      issue("error", "ARENA_CONTRADICTION", loc, `Wall "${wallId}" doesn't exist at this point in the fight.`);
      return null;
    }
    if (w.state === "broken") {
      issue("error", "ARENA_CONTRADICTION", loc, `Wall "${wallId}" is already broken and can't be used again this round.`);
      return null;
    }
    if (w.state === "intact") { w.state = "marked"; return "splat"; }
    w.state = "broken";
    return "break";
  }
  function checkArenaClaims(claims: Record<string, unknown> | undefined, loc: Loc) {
    if (!claims) return;
    for (const [id, claim] of Object.entries(claims)) {
      const actual: Record<string, unknown> | undefined =
        (arena.sections[id] as unknown as Record<string, unknown>) ?? (arena.walls[id] as unknown as Record<string, unknown>);
      if (!actual) {
        issue("error", "ARENA_CONTRADICTION", loc, `Claims arena element "${id}", which doesn't exist.`);
        continue;
      }
      for (const [k, v] of Object.entries(claim as Record<string, unknown>)) {
        const a = actual[k] ?? (k === "state" ? "intact" : undefined);
        if (a !== v) issue("error", "ARENA_CONTRADICTION", loc, `Arena ${id}.${k}: claimed ${String(v)}, computed ${String(a)}.`);
      }
    }
  }

  // ---------- events ----------
  function applyEvents(events: FightEvent[] | undefined, loc: Loc, result: string[]) {
    for (const ev of events ?? []) {
      switch (ev.type) {
        case "crack": crack(ev.section, loc, "Arena event (crack)"); break;
        case "wall": {
          if (!ev.wall) break;
          const w = arena.walls[ev.wall];
          if (!w) issue("error", "ARENA_CONTRADICTION", loc, `Arena event on wall "${ev.wall}", which doesn't exist.`);
          else if (ev.state) w.state = ev.state;
          break;
        }
        case "ko": {
          const names: string[] = [];
          for (const id of ev.fighters ?? []) {
            const f = fighters[id];
            if (!f) { issue("error", "REQUIREMENT_UNMET", loc, `KO event names "${id}", who isn't in this fight.`); continue; }
            if (!f.ko) { koFighter(f, `#${loc.step}`); names.push(f.name); }
          }
          const extra = ev.extra ? ` and ${ev.extra} more` : "";
          result.push(`${names.join(", ")}${extra} out`);
          issue("warning", "RULE_UNDEFINED", loc, `Accepted as written, not computed: ${ev.reason}`);
          break;
        }
        case "set": {
          const f = fighters[ev.fighter];
          if (!f) { issue("error", "REQUIREMENT_UNMET", loc, `Set event names "${ev.fighter}", who isn't in this fight.`); break; }
          applySets(f, ev.values);
          result.push(`${f.name}: ${Object.entries(ev.values).map(([k, v]) => `${k} ${v}`).join(", ")}`);
          issue("warning", "RULE_UNDEFINED", loc, `Set by the choreography, not computed: ${ev.reason}`);
          break;
        }
        case "exitState": {
          const f = fighters[ev.fighter];
          if (f?.inStates.delete(ev.state)) result.push(`${f.name} leaves ${f.kit.states?.[ev.state]?.name ?? ev.state}`);
          else issue("error", "REQUIREMENT_UNMET", loc, `${f?.name ?? ev.fighter} isn't in ${ev.state}.`);
          break;
        }
        case "tier": {
          const f = fighters[ev.fighter];
          if (f) { f.tier = ev.tier; result.push(`${f.name} → Tier ${ev.tier}`); }
          break;
        }
        case "note": result.push(ev.reason); break;
      }
    }
  }
  function applySets(f: F, values: Record<string, number>) {
    for (const [k, v] of Object.entries(values)) {
      if (k === "health") { f.health = v; if (v > 0) { f.ko = false; f.koAt = null; f.bodiless = false; } }
      else if (k === "guard") f.guard = v;
      else if (k === "exhaustion") { f.exhaustion = v; updateStage(f); }
      else if (k === "tier") f.tier = v;
      else if (k in f.stacks) f.stacks[k].n = v;
      else f.res[k] = v;
    }
    f.vulnerable = null;
    f.adv = null;
  }

  // ---------- claims ----------
  function checkClaims(claims: Record<string, FighterClaim> | undefined, loc: Loc, what: string) {
    if (!claims) return;
    for (const [fid, claim] of Object.entries(claims)) {
      const f = fighters[fid];
      if (!f) { issue("error", "LEDGER_MISMATCH", loc, `${what} names "${fid}", who isn't in this fight.`); continue; }
      for (const [k, v] of Object.entries(claim)) {
        if (v === undefined) continue;
        let actual: unknown;
        if (k === "health") actual = f.health;
        else if (k === "guard") actual = f.guard;
        else if (k === "exhaustion") actual = f.exhaustion;
        else if (k === "tier") actual = f.tier;
        else if (k === "ko") actual = f.ko;
        else if (k === "inState") {
          if (!f.inStates.has(String(v))) issue("error", "LEDGER_MISMATCH", loc, `${what}: ${f.name} should be in ${v}; computed: ${[...f.inStates].join(", ") || "no state"}.`);
          continue;
        } else if (k === "condition") {
          if (!f.conditions.has(String(v))) {
            issue("error", "LEDGER_MISMATCH", loc, `${what}: ${f.name} should be ${v}; computed conditions: ${[...f.conditions].join(", ") || "none"}.`);
          }
          continue;
        } else if (k === "state") actual = f.ko && f.kit.koByHits ? f.kit.koByHits.label ?? "KO" : f.vulnerable?.state ?? (f.ko ? "KO" : null);
        else if (k in f.res) actual = f.res[k];
        else if (all().some(o => o.kit.inflicts?.some(i => i.key === k))) actual = f.stacks[k]?.n ?? 0;
        else { issue("error", "LEDGER_MISMATCH", loc, `${what}: ${f.name} has no resource "${k}".`); continue; }
        if (actual !== v) {
          const draining = [...f.inStates].map(s => f.kit.states?.[s]).find(s => s?.drainPerSecond?.resource === k);
          if (draining) {
            issue("warning", "UNTIMED", loc, `${what}: ${f.name} ${k} claimed ${v}, computed ${actual} before ${draining.name}'s untimed drain. Can't check.`);
          } else {
            issue("error", "LEDGER_MISMATCH", loc, `${what}: ${f.name} ${k} claimed ${v}, computed ${actual}.`);
          }
        }
      }
    }
  }

  // ---------- outcomes ----------
  function applyOutcome(a: Attack, outcome: Outcome, loc: Loc, result: string[], fromDefender = false) {
    const { attacker: att, target: def, move } = a;
    const ex = rules.exhaustion;
    const who = fromDefender ? `${att.name}'s ` : "";
    att.last = { input: a.token, outcome };

    if (def.ko && outcome !== "whiff" && outcome !== "interrupted" && !koReported.has(`${loc.round}:${def.id}`)) {
      koReported.add(`${loc.round}:${def.id}`);
      issue("error", "REQUIREMENT_UNMET", loc,
        `${def.name} was already ${def.kit.koByHits?.label ?? "KO'd"} at ${def.koAt}${def.kit.koByHits ? ` (${def.kit.character} rule: ${def.kit.koByHits.conversion} conversion or ${def.kit.koByHits.normal} normal hits)` : ""}. The ledger continues as written (reported once per round).`);
    }
    if ((outcome === "block" || outcome === "perfect-guard") && move.kind === "throw") {
      issue("error", "REQUIREMENT_UNMET", loc, `${a.token} is a throw: throws can't be blocked or Perfect Guarded.`);
      return;
    }
    if (outcome === "perfect-guard" && def.conditions.has("Shame")) {
      issue("error", "REQUIREMENT_UNMET", loc, `${def.name} is under Shame and can't Perfect Guard.`);
    }
    if (outcome === "hit" && move.airTargetOnly && !def.airborne) {
      issue("error", "REQUIREMENT_UNMET", loc, `${a.token} only connects against an airborne target, and ${def.name} is grounded.`);
    }

    const blockAdv = move.onBlock == null ? null : move.onBlock - a.recoveryPenalty;

    switch (outcome) {
      case "whiff":
        addExh(att, ex.whiff);
        att.adv = null; def.adv = null;
        if (def.vulnerable && !fromDefender) def.vulnerable = null;
        result.push(`${who}${a.token} whiffs`);
        return;
      case "interrupted":
        warnOnce("interrupted-cost", "RULE_UNDEFINED", loc, "The Exhaustion cost of an attack that gets interrupted is undefined (treated as none).");
        result.push(`interrupts ${att.name}'s ${a.token}`);
        return;
      case "block":
      case "perfect-guard": {
        addExh(att, ex.blocked);
        if (outcome === "block") {
          const gd = move.guardDamage;
          if (gd == null) warnOnce(`gd-${att.kit.id}-${a.token}`, "RULE_UNDEFINED", loc, `${att.kit.character} ${a.token} has no guard damage value (treated as 0).`);
          def.guard -= gd ?? 0;
          resourceEvent(att, "blocked", loc);
          result.push(`${who}${a.token} blocked`);
        } else {
          def.guard -= rules.perfectGuard.guardDamage;
          resourceEvent(att, "perfectGuarded", loc);
          resourceEvent(def, "perfectGuard", loc);
          def.lastPG = true;
          result.push(fromDefender ? `Perfect Guards ${att.name}'s ${a.token}` : `${a.token} Perfect Guarded`);
        }
        if (blockAdv != null) { att.adv = blockAdv; def.adv = -blockAdv; }
        if (def.guard <= 0) {
          def.guard = rules.guardBreak.refill;
          const st = rules.states[rules.guardBreak.state];
          def.vulnerable = { state: rules.guardBreak.state, window: st?.window ?? null, convertible: st?.convertible ?? false };
          result.push(`guard break → ${rules.guardBreak.state}, guard refills to ${rules.guardBreak.refill}`);
        } else if (def.vulnerable) def.vulnerable = null;
        return;
      }
      case "absorbed":
      case "hit": {
        if (outcome === "absorbed") {
          resourceEvent(def, "absorb", loc);
          warnOnce("armour-damage", "RULE_UNDEFINED", loc, "Damage taken through armour is undefined (full damage applied).");
        }
        const v = a.wasVulnerable;
        const converting = outcome === "hit" && !!v?.convertible;
        if (a.step.conversion && !converting) {
          issue("error", "REQUIREMENT_UNMET", loc, `Claims a conversion, but ${def.name} isn't in a convertible state${v ? ` (${v.state} is not convertible)` : ""}.`);
        }
        if (v && v.window != null && a.startup != null && a.startup > v.window && outcome === "hit") {
          issue("error", "WINDOW_MISS", loc, `${a.token} (${a.startup}f) doesn't fit ${def.name}'s ${v.state} window (~${v.window}f).`);
        }
        let dmg = move.damage;
        if (dmg == null) {
          warnOnce(`dmg-${att.kit.id}-${a.token}`, "RULE_UNDEFINED", loc, `${att.kit.character} ${a.token} has no damage value (treated as 0).`);
          dmg = 0;
        }
        if (move.damagePerResource && outcome === "hit") {
          const r = move.damagePerResource;
          const used = att.res[r.resource] ?? 0;
          dmg += used * r.perUnit;
          att.res[r.resource] = 0;
          result.push(`spends all ${used} ${r.resource}`);
        }
        const lv = layerOf(att);
        const bonus = (att.kit.layers ?? []).find(l => l.level === lv)?.damageBonus ?? 0;
        let total = dmg * (1 + bonus);
        if (converting) total *= rules.conversionMultiplier;
        total = Math.round(total);
        const wasDown = def.ko;
        if (!def.kit.koByHits) def.health = Math.max(0, def.health - total);
        if (outcome === "hit") {
          resourceEvent(att, "hit", loc);
          if (converting) resourceEvent(att, `convert:${v!.state}`, loc);
          for (const [rid, g] of Object.entries(move.onHitGain ?? {})) { att.res[rid] = (att.res[rid] ?? 0) + g; clampRes(att, rid); }
          const isGrab = move.grab ?? move.kind === "throw";
          if (isGrab) {
            resourceEvent(att, "grab", loc);
            for (const inf of att.kit.inflicts ?? []) {
              if (inf.on !== "grab") continue;
              const cur = def.stacks[inf.key]?.n ?? 0;
              def.stacks[inf.key] = { n: Math.min(inf.max, cur + inf.amount), by: att.id };
              result.push(`${inf.label} ${def.stacks[inf.key].n}`);
            }
          }
        }
        const dmgText = def.kit.koByHits ? (converting ? "conversion" : "hit") : `${total}${converting ? ` (conversion ×${rules.conversionMultiplier} on ${v!.state})` : ""}`;
        result.push(def.kit.koByHits
          ? `${a.token} ${outcome === "hit" ? "hits" : "absorbed"} ${def.name}${converting ? ` (conversion on ${v!.state})` : ""}`
          : `${a.token} ${outcome === "hit" ? "hits" : "absorbed"} for ${dmgText}`);

        // KO
        let koNow = false;
        if (def.kit.koByHits && outcome === "hit" && !def.ko) {
          if (converting) def.hits.conversion++; else def.hits.normal++;
          if (def.hits.conversion >= def.kit.koByHits.conversion || def.hits.normal >= def.kit.koByHits.normal) {
            def.ko = true; def.koAt = `#${loc.step}`; koNow = true;
            result.push(`${def.name} ${def.kit.koByHits.label ?? "KO"}`);
          }
        }
        if (!def.kit.koByHits && def.health <= 0 && !wasDown) {
          def.health = 0;
          def.vulnerable = null;
          if (def.kit.respawn && def.tier >= def.kit.respawn.minTier) { def.bodiless = true; result.push(`${def.name} is bodiless`); }
          else { koFighter(def, `#${loc.step}`); result.push(`${def.name} down`); }
        }

        // a hit ends the target's airborne sequence (slams, launches and knockdowns all bring them down)
        def.airborne = false; def.airUsed = false; def.rebound = false; def.landingDue = null;
        // new state
        if (!koNow) def.vulnerable = null;
        let state: string | null = converting ? (a.step.env?.terminal ?? "softKD") : (a.step.counterHit && move.counterHitState) || move.hitState || a.step.env?.terminal || null;
        if (!state && move.onHit == null && !move.onHitGain) {
          warnOnce(`state-${att.kit.id}-${a.token}`, "RULE_UNDEFINED", loc, `${att.kit.character} ${a.token} has no hit state or hit advantage; set env.terminal on the step.`);
        }
        if (a.step.env?.wall) {
          if (!move.wall && !converting && !move.carry) {
            issue("error", "REQUIREMENT_UNMET", loc, `${a.token} can't wall splat: it isn't a conversion ragdoll, a carry, or a splat move.`);
          } else {
            const w = wallHit(a.step.env.wall, loc);
            if (w === "splat") {
              state = "wallSplat";
              if (!converting && move.wall?.range == null && rules.states.wallSplat?.carryRange == null) {
                issue("warning", "RULE_UNDEFINED", loc,
                  `Wall splat after a carry${move.carry ? ` (${move.carry} widths)` : ""}: the range gate for converting is undefined, so whether ${att.name} can reach isn't checked.`);
              }
            } else if (w === "break") {
              state = "wallBreak";
              result.push(`wall ${a.step.env.wall} breaks`);
            }
          }
        }
        if (state === "groundBounce" || (a.step.env?.section && state !== "wallSplat" && state !== "wallBreak")) {
          const c = crack(a.step.env?.section, loc, `${a.token}'s ground bounce`);
          if (c === "crater") {
            result.push(`section ${a.step.env!.section} craters`);
            if (!rules.craterBounceStillBounces) state = "floorBreak";
          } else if (c === "crack") result.push(`section ${a.step.env!.section} cracks`);
        }
        if (state && rules.states[state]) {
          const st = rules.states[state];
          def.vulnerable = { state, window: st.window, convertible: st.convertible, rangeGated: st.rangeGated };
          att.adv = null; def.adv = null;
          result.push(`→ ${state}`);
        } else if (state && rules.terminal[state]) {
          const t = rules.terminal[state];
          att.adv = t.advantage; def.adv = -t.advantage;
          if (state !== "wallBreak") def.vulnerable = { state: "downed", window: null, convertible: false };
          result.push(`→ ${state}`);
        } else if (move.onHit != null) {
          const adv = move.onHit - a.recoveryPenalty;
          att.adv = adv; def.adv = -adv;
        }
        if (outcome === "hit" && move.hitEffects?.includes("rebound")) {
          att.airborne = true;
          att.rebound = true;
          att.landingDue = null;
          result.push("Rebound available");
        }
        return;
      }
    }
  }

  // ---------- run ----------
  const reportRounds: Report["rounds"] = [];
  const start: Record<string, FighterSnapshot> = {};
  for (const f of all()) start[f.id] = snapshot(f);
  let pendings: Attack[] = [];
  let pendingNotes: string[] = [];

  fight.rounds.forEach((round: Round, ri: number) => {
    const rloc: Loc = { round: ri + 1, roundName: round.name };
    if ((fight.roundMode ?? "phases") === "rounds" && ri > 0) {
      for (const f of all())
        for (const [rid, def] of Object.entries(f.resDefs)) if (def.resetsAtRoundStart) f.res[rid] = def.start ?? 0;
    }
    const prevHadKO = ri > 0 && fight.rounds[ri - 1].steps.some(st => st.events?.some(e => e.type === "ko"));
    if (round.sets || prevHadKO) {
      for (const f of all()) {
        f.airborne = false; f.airUsed = false; f.rebound = false; f.landingDue = null;
        f.vulnerable = null; f.adv = null; f.guarding = false; f.lastPG = false;
        if (f.ko && !f.kit.koByHits) { /* stays down until a set revives them */ }
      }
    }
    for (const [fid, values] of Object.entries(round.sets ?? {})) {
      const f = fighters[fid];
      if (!f) { issue("error", "REQUIREMENT_UNMET", rloc, `Round sets values for "${fid}", who isn't in this fight.`); continue; }
      applySets(f, values);
      issue("warning", "RULE_UNDEFINED", rloc,
        `${f.name} starts the round with ${Object.entries(values).map(([k, v]) => `${k} ${v}`).join(", ")}: set by the choreography${round.setReason ? ` (${round.setReason})` : ""}, not computed.`);
    }
    const startArena = arenaSummary();
    checkClaims(round.claims, rloc, "Round start");
    checkArenaClaims(round.arena, rloc);
    const rows: LedgerRow[] = [];

    for (const step of round.steps) {
      const actor = step.actor ? fighters[step.actor] : undefined;
      const loc: Loc = { ...rloc, step: step.n, actor: actor?.name ?? step.actor, input: step.input, ...(step.inferred ? { inferred: true } : {}) };
      const result: string[] = [];
      pendingNotes = [];

      if (step.actor && !actor) {
        issue("error", "REQUIREMENT_UNMET", loc, `Actor "${step.actor}" isn't in this fight.`);
        continue;
      }
      if (!actor) {
        // narration-only step
        applyEvents(step.events ?? step.arenaEvents, loc, result);
        checkClaims(step.claims, loc, `Step ${step.n}`);
        checkArenaClaims(step.arena, loc);
        const snap: Record<string, FighterSnapshot> = {};
        for (const f of all()) snap[f.id] = snapshot(f);
        rows.push({ round: ri + 1, step: step.n, actor: "—", input: step.input, result: result.join("; "), note: step.note, inferred: step.inferred, fighters: snap, arena: arenaSummary() });
        continue;
      }

      if (step.at != null && actor.adv !== step.at) {
        issue("error", "ADVANTAGE_MISMATCH", loc, `${actor.name} claimed to act at ${fmt(step.at)}, computed ${actor.adv == null ? "unknown" : fmt(actor.adv)}.`);
      }
      if (actor.ko && !koReported.has(`${loc.round}:${actor.id}`)) {
        koReported.add(`${loc.round}:${actor.id}`);
        issue("error", "REQUIREMENT_UNMET", loc, `${actor.name} is ${actor.kit.koByHits?.label ?? "down"} (since ${actor.koAt}) and can't act. Reported once per round; the ledger continues as written.`);
      }
      const stage = stageOf(actor);
      if (stage.cannotAct) issue("error", "REQUIREMENT_UNMET", loc, `${actor.name} is in Collapse (Exhaustion 100) and can't act.`);

      actor.guarding = false;
      if (actor.vulnerable) actor.vulnerable = null; // acting means they're out of it

      const attacks: Attack[] = [];
      let tokenFailed = false;
      const tokens = step.input.split(",").map(s => s.trim()).filter(Boolean);
      for (const token of tokens) {
        const mv = rules.movement[token];
        if (mv) {
          if (actor.bodiless) issue("error", "REQUIREMENT_UNMET", loc, `${actor.name} is bodiless: only a respawn is possible.`);
          if (mv.landing) {
            if (actor.rebound) {
              issue("error", "FRAME_MISMATCH", loc,
                `Landing recovery after a landed R1→f+2: it now grants Rebound (no landing recovery, approved 2026-12-15). This beat predates that rule.`);
            } else if (step.startup != null && actor.landingDue != null && step.startup !== actor.landingDue) {
              issue("error", "FRAME_MISMATCH", loc, `Landing claimed ${step.startup}f; the last air move lands in ${actor.landingDue}f.`);
            } else if (actor.landingDue == null && !actor.airborne) {
              issue("warning", "RULE_UNDEFINED", loc, `${actor.name} lands, but no air move with a landing value preceded it.`);
            }
            result.push(`lands${actor.landingDue != null ? ` (${actor.landingDue}f)` : ""}`);
            actor.airborne = false; actor.airUsed = false; actor.landingDue = null; actor.rebound = false;
            continue;
          }
          if (mv.exhaustion === "dash") addExh(actor, rules.exhaustion.dash);
          if (mv.guarding) actor.guarding = true;
          if (token !== "—" && token !== "guard" && actor.airborne) { actor.airborne = false; actor.airUsed = false; actor.rebound = false; }
          continue;
        }
        const variants = actor.kit.moves.filter(m => m.input === token);
        if (step.expect === "empty") {
          if (variants.some(m => m.tier <= actor.tier)) issue("error", "REQUIREMENT_UNMET", loc, `Expected ${token} to be an empty slot, but ${actor.name}'s kit has it at this tier.`);
          else result.push(`${token}: empty slot, nothing comes out`);
          continue;
        }
        if (variants.length === 0) {
          issue("error", "UNKNOWN_MOVE", loc, `${actor.name} has no move "${token}" in the kit.`);
          continue;
        }
        const inTier = variants.filter(m => m.tier <= actor.tier);
        if (inTier.length === 0) {
          const need = Math.min(...variants.map(m => m.tier));
          issue("error", "REQUIREMENT_UNMET", loc, `${token} unlocks at Tier ${need}; ${actor.name} is Tier ${actor.tier}.`);
          continue;
        }
        let move: Move | null = null;
        let firstFail: string | null = null;
        for (const m of inTier) {
          const reqs = [...(m.requires ?? [])];
          const needsBodiless = reqs.some(r => r.type === "bodiless");
          const fails = reqs.map(r => reqFailure(r, actor)).filter((x): x is string => !!x);
          if (actor.bodiless && !needsBodiless) fails.push(`${actor.name} is bodiless`);
          if (fails.length === 0) { move = m; break; }
          firstFail ??= fails.join("; ");
        }
        if (!move) {
          issue("error", "REQUIREMENT_UNMET", loc, `${token}: ${firstFail}.`);
          continue;
        }
        const statesAtStart = new Set(actor.inStates);
        // costs: base, state override, state per-use
        let cost: Record<string, number> = { ...(move.cost ?? {}) };
        for (const st of actor.inStates) if (move.stateCost?.[st]) cost = { ...move.stateCost[st] };
        const perUse: string[] = [];
        for (const sid of actor.inStates) {
          const st = actor.kit.states?.[sid];
          if (st?.costPerUse && token.startsWith(st.costPerUse.prefix)) {
            cost[st.costPerUse.resource] = (cost[st.costPerUse.resource] ?? 0) + st.costPerUse.amount;
            perUse.push(sid);
          }
        }
        for (const [rid, amt] of Object.entries(cost)) {
          const have = actor.res[rid] ?? 0;
          if (have < amt) issue("error", "RESOURCE_BELOW_COST", loc, `${token} costs ${amt} ${rid}; ${actor.name} has ${have}.`);
          else { actor.res[rid] = have - amt; result.push(`−${amt} ${rid}`); }
        }
        for (const sid of perUse) {
          const st = actor.kit.states![sid];
          if (st.exitBelow && (actor.res[st.exitBelow.resource] ?? 0) < st.exitBelow.amount) {
            actor.inStates.delete(sid);
            pendingNotes.push(`${st.name} ends`);
          }
        }
        const su = startupOf(move, actor);
        const fx = move.effects ?? [];
        const isAir = (move.requires ?? []).some(r => r.type === "airborne");
        if (fx.includes("enterAir")) {
          if (actor.airborne && actor.airUsed) issue("error", "REQUIREMENT_UNMET", loc, `${token}: one Sky Step per airborne sequence; ${actor.name} hasn't touched ground.`);
          actor.airborne = true; actor.airUsed = true; actor.rebound = false; actor.landingDue = move.landing ?? null;
        } else if (!isAir && move.kind !== "state" && actor.airborne) {
          actor.airborne = false; actor.airUsed = false; actor.rebound = false; actor.landingDue = null; // implied landing
        }
        if (fx.includes("resetAirLimit")) { actor.airUsed = false; actor.rebound = false; }
        for (const e of fx) {
          if (e.startsWith("enterState:")) {
            const sid = e.slice("enterState:".length);
            actor.inStates.add(sid);
            result.push(`enters ${actor.kit.states?.[sid]?.name ?? sid}`);
          } else if (e.startsWith("exitState:")) {
            const sid = e.slice("exitState:".length);
            if (actor.inStates.delete(sid)) result.push(`leaves ${actor.kit.states?.[sid]?.name ?? sid}`);
          }
        }
        if (fx.includes("respawn") && actor.kit.respawn) {
          actor.bodiless = false;
          actor.health = actor.kit.respawn.restores.health;
          warnOnce(`respawn-${actor.kit.id}`, "RULE_UNDEFINED", loc, `What ${actor.kit.character}'s respawn restores besides health is undefined.`);
          result.push(`${actor.name} respawns at ${actor.health}`);
        }
        if (move.costUndefined) warnOnce(`cost-${actor.kit.id}-${token}`, "RULE_UNDEFINED", loc, `${actor.kit.character} ${token}: ${move.costUndefined} No number is written, so nothing is charged.`);
        if (move.kind === "state" && move.startup == null && !fx.includes("respawn")) {
          warnOnce(`frames-${actor.kit.id}-${token}`, "RULE_UNDEFINED", loc, `${actor.kit.character} ${token} has no frame values defined.`);
        }
        if (fx.includes("enterAir") || move.kind === "state" || move.kind === "movement") {
          actor.last = { input: token, outcome: null };
          if (step.startup != null && tokens[tokens.length - 1] === token && su.total != null && su.total !== step.startup) {
            issue("error", "FRAME_MISMATCH", loc, `${token}: claimed ${step.startup}f, computed ${su.total}f${su.mods.length ? ` (${su.base} base ${su.mods.join(", ")})` : ""}.`);
          }
          if (!fx.some(e => e.startsWith("enterState:")) && !fx.includes("respawn")) result.push(token === "R1" && fx.includes("enterAir") ? "Sky Step" : token);
          continue;
        }
        const tgts = targetsOf(actor, step, loc);
        if (!tgts.length) tokenFailed = true;
        const isAoE = (step.targets?.length ?? 0) > 1 || !!step.extraTargets;
        if (isAoE && ![...statesAtStart].some(s => actor.kit.states?.[s]?.aoe)) {
          issue("error", "REQUIREMENT_UNMET", loc, `${token} hits several targets, but ${actor.name} isn't in an area-of-effect state.`);
        }
        if (step.startup != null && su.total != null && su.total !== step.startup) {
          issue("error", "FRAME_MISMATCH", loc, `${token}: claimed ${step.startup}f startup, computed ${su.total}f${su.mods.length ? ` (${su.base} base ${su.mods.join(", ")})` : ""}.`);
        }
        if (isAir) actor.landingDue = move.landing ?? null;
        for (const target of tgts) {
          attacks.push({
            attacker: actor, target, move, token, startup: su.total,
            recoveryPenalty: rules.recoveryPenaltyAffectsAdvantage ? stageOf(actor).recovery ?? 0 : 0,
            advAtStart: actor.adv, wasVulnerable: target.vulnerable ? { ...target.vulnerable } : null, step,
          });
        }
        if (fx.includes("land") && !(step.outcome === "hit" && move.hitEffects?.includes("rebound"))) {
          actor.airborne = false; actor.airUsed = false;
        }
      }
      actor.lastPG = false;

      // resolve a pending attack
      if (step.resolves) {
        let p: Attack | undefined;
        if (step.resolvesFor) p = pendings.find(x => x.attacker.id === step.resolvesFor);
        else p = pendings.find(x => x.attacker === actor) ?? pendings.find(x => x.target === actor);
        if (!p) issue("error", "UNRESOLVED_ATTACK", loc, `Resolves "${step.resolves}", but there's no pending attack to resolve.`);
        else {
          pendings = pendings.filter(x => x !== p);
          applyOutcome(p, step.resolves, loc, result, p.attacker !== actor);
        }
      }
      if (step.interrupts) {
        const p = pendings.find(x => x.target === actor);
        if (!p) issue("error", "UNRESOLVED_ATTACK", loc, `Interrupts, but there's no pending attack on ${actor.name} to interrupt.`);
        else if (!attacks.length) issue("error", "REQUIREMENT_UNMET", loc, `Interrupts with no attack.`);
        else {
          const mine = attacks[0];
          const theirs = p.startup;
          const behind = p.advAtStart != null && p.advAtStart < 0 ? -p.advAtStart : 0;
          if (theirs != null && mine.startup != null && !(mine.startup < theirs + behind)) {
            issue("error", "REQUIREMENT_UNMET", loc,
              `${mine.token} (${mine.startup}f) can't interrupt ${p.token} (${theirs}f at ${fmt(-behind)}): it lands on frame ${theirs + behind}.`);
          }
          pendings = pendings.filter(x => x !== p);
          applyOutcome(p, "interrupted", loc, result);
        }
      }

      if (attacks.length) {
        if (step.outcome) {
          for (const a of attacks) applyOutcome(a, step.outcome, loc, result);
          if (step.extraTargets) result.push(`and ${step.extraTargets} more`);
        } else if (!step.resolves) {
          const old = pendings.find(x => x.attacker === actor);
          if (old) {
            issue("warning", "UNRESOLVED_ATTACK", loc, `${actor.name}'s ${old.token} from step ${old.step.n} never resolved.`);
            pendings = pendings.filter(x => x !== old);
          }
          pendings.push(attacks[0]);
          result.push(`${attacks[0].token} pending (${attacks[0].startup ?? "?"}f), resolved later`);
          actor.last = { input: attacks[0].token, outcome: null };
        }
      } else if (step.outcome && !tokenFailed && errors.at(-1)?.step !== step.n) {
        issue("error", "REQUIREMENT_UNMET", loc, `Step gives an outcome (${step.outcome}) but contains no attack.`);
      }
      if (step.resolves && !attacks.length) actor.last = { input: tokens[tokens.length - 1] ?? "", outcome: null };
      if (step.resolves === "perfect-guard") actor.lastPG = true;

      applyEvents([...(step.arenaEvents ?? []), ...(step.events ?? [])], loc, result);
      for (const f of all()) checkTierUp(f, loc);
      result.push(...pendingNotes);

      for (const [fid, v] of Object.entries(step.adv ?? {})) {
        const f = fighters[fid];
        if (!f) { issue("error", "ADVANTAGE_MISMATCH", loc, `Advantage claim for "${fid}", who isn't in this fight.`); continue; }
        if (f.adv !== v) {
          const a = attacks.find(x => x.attacker === f);
          const why = a && a.recoveryPenalty ? ` — ${stageOf(f).name} adds +${a.recoveryPenalty}f recovery, which the claim leaves out` : "";
          issue("error", "ADVANTAGE_MISMATCH", loc, `${f.name} claimed ${fmt(v)}, computed ${f.adv == null ? "unknown" : fmt(f.adv)}${why}.`);
        }
      }
      checkClaims(step.claims, loc, `Step ${step.n}`);
      checkArenaClaims(step.arena, loc);

      const snap: Record<string, FighterSnapshot> = {};
      for (const f of all()) snap[f.id] = snapshot(f);
      rows.push({ round: ri + 1, step: step.n, actor: actor.name, input: step.input, result: result.join("; "), note: step.note, inferred: step.inferred, fighters: snap, arena: arenaSummary() });
    }
    for (const p of pendings) {
      issue("warning", "UNRESOLVED_ATTACK", rloc, `${p.attacker.name}'s ${p.token} from step ${p.step.n} never resolved by round end.`);
    }
    pendings = [];
    reportRounds.push({ name: round.name, rows, end: round.end, startArena });
  });

  checkClaims(fight.final, { round: fight.rounds.length, roundName: "final" }, "Final");

  const final: Record<string, FighterSnapshot> = {};
  for (const f of all()) final[f.id] = snapshot(f);
  return { fight: fight.title, pass: errors.length === 0, errors, warnings, rounds: reportRounds, start, final, arena };
}

function fmt(n: number): string { return n > 0 ? `+${n}` : n === 0 ? "±0" : `−${-n}`; }
