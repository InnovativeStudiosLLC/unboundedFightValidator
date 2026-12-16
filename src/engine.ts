import type {
  Arena, Fight, FighterClaim, FighterSnapshot, Issue, IssueCode, Kit, LedgerRow, Move, Outcome,
  Report, Requirement, Round, Rules, Stage, Step,
} from "./types.ts";

interface Vuln { state: string; window: number | null; convertible: boolean; rangeGated?: boolean }

interface F {
  id: string;
  kit: Kit;
  tier: number;
  health: number;
  guard: number;
  exhaustion: number;
  res: Record<string, number>;
  conditions: Set<string>;
  vulnerable: Vuln | null;
  adv: number | null;
  airborne: boolean;
  airUsed: boolean;
  guarding: boolean;
  bodiless: boolean;
  ko: boolean;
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

interface Loc { round: number; roundName: string; step?: number | string; actor?: string; input?: string }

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
  const warnOnce = (key: string, code: IssueCode, loc: Loc, message: string) => {
    if (warnedOnce.has(key)) return;
    warnedOnce.add(key);
    issue("warning", code, loc, message);
  };

  // ---------- fighters ----------
  const fighters: Record<string, F> = {};
  for (const entry of fight.fighters) {
    const kit = kits[entry.id];
    const res: Record<string, number> = {};
    for (const [rid, def] of Object.entries(kit.resources ?? {})) res[rid] = entry.start.resources?.[rid] ?? def.start ?? 0;
    fighters[entry.id] = {
      id: entry.id, kit, tier: entry.tier,
      health: entry.start.health, guard: entry.start.guard, exhaustion: entry.start.exhaustion,
      res, conditions: new Set(entry.start.conditions ?? []), vulnerable: null, adv: null,
      airborne: false, airUsed: false, guarding: false, bodiless: false, ko: false, last: null, lastPG: false,
    };
    updateStage(fighters[entry.id]);
  }
  const ids = Object.keys(fighters);
  const name = (f: F) => f.kit.character;

  const fightLoc: Loc = { round: 0, roundName: "fight" };
  for (const f of Object.values(fighters)) {
    for (const [rid, def] of Object.entries(f.kit.resources ?? {})) {
      if (def.decay) {
        issue("warning", "UNTIMED", fightLoc,
          `${name(f)}'s ${rid} decays after ${def.decay.afterFrames}f without contact, but steps carry no frame timing, so decay isn't checked.`);
      }
    }
  }
  issue("warning", "UNTIMED", fightLoc,
    `Exhaustion rest (${rules.exhaustion.restFrames}f idle, then −${rules.exhaustion.restDrainPerSecond}%/s) isn't checked: steps carry no frame timing.`);
  if (rules.guardRegenPerSecond == null) {
    issue("warning", "RULE_UNDEFINED", fightLoc, "Guard regeneration rate is undefined (Winded halves it). The validator assumes no regen.");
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
  function resourceEvent(f: F, ev: "hit" | "absorb" | "blocked" | "perfectGuarded") {
    for (const [rid, def] of Object.entries(f.kit.resources ?? {})) {
      const d = def.events?.[ev];
      if (d == null) continue;
      let v = (f.res[rid] ?? 0) + d;
      if (def.min != null) v = Math.max(def.min, v);
      if (def.max != null) v = Math.min(def.max, v);
      f.res[rid] = v;
    }
  }
  function opponentOf(actor: F, step: Step, loc: Loc): F | null {
    if (step.target) {
      const t = fighters[step.target];
      if (!t) issue("error", "REQUIREMENT_UNMET", loc, `Target "${step.target}" isn't in this fight.`);
      return t ?? null;
    }
    const others = ids.filter(i => i !== actor.id);
    if (others.length !== 1) {
      issue("error", "REQUIREMENT_UNMET", loc, `More than two fighters: the step needs a "target".`);
      return null;
    }
    return fighters[others[0]];
  }
  function startupOf(m: Move, f: F): number | null {
    const s = m.startup;
    let base: number | null;
    if (s == null) base = null;
    else if (typeof s === "number") base = s;
    else base = (f.airborne ? s.air : s.ground) ?? s.ground ?? s.air ?? null;
    if (base == null) return null;
    return base + (stageOf(f).startup ?? 0);
  }
  function reqFailure(r: Requirement, f: F): string | null {
    switch (r.type) {
      case "airborne": return f.airborne ? null : "must be airborne";
      case "bodiless": return f.bodiless ? null : "only from the bodiless state";
      case "afterHit":
        return f.last?.input === r.input && f.last.outcome === "hit" ? null : `only after ${r.input} hits`;
      case "afterPerfectGuard": return f.lastPG ? null : "only from a Perfect Guard";
      case "minResource":
        return (f.res[r.resource] ?? 0) >= r.amount ? null : `needs ${r.resource} ≥ ${r.amount}`;
    }
  }
  function snapshot(f: F): FighterSnapshot {
    return {
      health: f.health, guard: f.guard, exhaustion: f.exhaustion, resources: { ...f.res }, layer: layerOf(f),
      conditions: [...f.conditions], state: f.ko ? "KO" : f.bodiless ? "bodiless" : f.vulnerable?.state ?? null, adv: f.adv,
    };
  }
  function arenaSummary(): string {
    const parts: string[] = [];
    for (const [id, s] of Object.entries(arena.sections)) {
      const lim = arena.strata.find(x => x.layer === s.layer)?.crackLimit ?? "?";
      parts.push(`${id}: L${s.layer} ${s.cracks}/${lim}${s.state === "crater" ? " crater" : ""}`);
    }
    for (const [id, w] of Object.entries(arena.walls)) parts.push(`${id}: ${w.state}`);
    return parts.join(" · ");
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
    arena.walls[`${sectionId}-lip`] ??= { state: "intact" };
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
  function applyArenaEvents(step: Step, loc: Loc) {
    for (const ev of step.arenaEvents ?? []) {
      if (ev.type === "crack") crack(ev.section, loc, "Arena event (crack)");
      else if (ev.type === "wall") {
        if (!ev.wall) continue;
        const w = arena.walls[ev.wall];
        if (!w) issue("error", "ARENA_CONTRADICTION", loc, `Arena event on wall "${ev.wall}", which doesn't exist.`);
        else if (ev.state) w.state = ev.state;
      }
    }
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
        else if (k === "condition") {
          if (!f.conditions.has(String(v))) {
            issue("error", "LEDGER_MISMATCH", loc, `${what}: ${name(f)} should be ${v}; computed conditions: ${[...f.conditions].join(", ") || "none"}.`);
          }
          continue;
        } else if (k === "state") actual = f.vulnerable?.state ?? null;
        else if (k in f.res) actual = f.res[k];
        else { issue("error", "LEDGER_MISMATCH", loc, `${what}: ${name(f)} has no resource "${k}".`); continue; }
        if (actual !== v) issue("error", "LEDGER_MISMATCH", loc, `${what}: ${name(f)} ${k} claimed ${v}, computed ${actual}.`);
      }
    }
  }

  // ---------- outcomes ----------
  function applyOutcome(a: Attack, outcome: Outcome, loc: Loc, result: string[]) {
    const { attacker: att, target: def, move } = a;
    const ex = rules.exhaustion;
    att.last = { input: a.token, outcome };

    if ((outcome === "block" || outcome === "perfect-guard") && move.kind === "throw") {
      issue("error", "REQUIREMENT_UNMET", loc, `${a.token} is a throw: throws can't be blocked or Perfect Guarded.`);
      return;
    }
    if (outcome === "perfect-guard" && def.conditions.has("Shame")) {
      issue("error", "REQUIREMENT_UNMET", loc, `${name(def)} is under Shame and can't Perfect Guard.`);
    }

    const blockAdv = move.onBlock == null ? null : move.onBlock - a.recoveryPenalty;

    switch (outcome) {
      case "whiff":
        addExh(att, ex.whiff);
        att.adv = null; def.adv = null;
        if (def.vulnerable) def.vulnerable = null;
        result.push(`${a.token} whiffs`);
        return;
      case "interrupted":
        warnOnce("interrupted-cost", "RULE_UNDEFINED", loc, "The Exhaustion cost of an attack that gets interrupted is undefined (treated as none).");
        result.push(`${name(att)}'s ${a.token} interrupted`);
        return;
      case "block":
      case "perfect-guard": {
        addExh(att, ex.blocked);
        if (outcome === "block") {
          const gd = move.guardDamage;
          if (gd == null) warnOnce(`gd-${att.id}-${a.token}`, "RULE_UNDEFINED", loc, `${name(att)} ${a.token} has no guard damage value (treated as 0).`);
          def.guard -= gd ?? 0;
          resourceEvent(att, "blocked");
          result.push(`${a.token} blocked`);
        } else {
          def.guard -= rules.perfectGuard.guardDamage;
          resourceEvent(att, "perfectGuarded");
          def.lastPG = true;
          result.push(`${a.token} Perfect Guarded`);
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
          resourceEvent(def, "absorb");
          warnOnce("armour-damage", "RULE_UNDEFINED", loc, "Damage taken through armour is undefined (full damage applied).");
        }
        // conversion
        const v = a.wasVulnerable;
        const converting = outcome === "hit" && !!v?.convertible;
        if (a.step.conversion && !converting) {
          issue("error", "REQUIREMENT_UNMET", loc, `Claims a conversion, but ${name(def)} isn't in a convertible state${v ? ` (${v.state} is not convertible)` : ""}.`);
        }
        if (v && v.window != null && a.startup != null && a.startup > v.window && outcome === "hit") {
          issue("error", "WINDOW_MISS", loc, `${a.token} (${a.startup}f) doesn't fit ${name(def)}'s ${v.state} window (~${v.window}f).`);
        }
        let dmg = move.damage;
        if (dmg == null) {
          warnOnce(`dmg-${att.id}-${a.token}`, "RULE_UNDEFINED", loc, `${name(att)} ${a.token} has no damage value (treated as 0).`);
          dmg = 0;
        }
        const lv = layerOf(att);
        const bonus = (att.kit.layers ?? []).find(l => l.level === lv)?.damageBonus ?? 0;
        let total = dmg * (1 + bonus);
        if (converting) total *= rules.conversionMultiplier;
        total = Math.round(total);
        def.health -= total;
        if (outcome === "hit") resourceEvent(att, "hit");
        result.push(`${a.token} ${outcome === "hit" ? "hits" : "absorbed"} for ${total}${converting ? ` (conversion ×${rules.conversionMultiplier} on ${v!.state})` : ""}`);

        if (def.health <= 0) {
          def.health = 0;
          def.vulnerable = null;
          if (def.kit.respawn && def.tier >= def.kit.respawn.minTier) { def.bodiless = true; result.push(`${name(def)} is bodiless`); }
          else { def.ko = true; result.push(`${name(def)} KO`); }
          return;
        }

        // new state
        def.vulnerable = null;
        let state: string | null = converting ? (a.step.env?.terminal ?? "softKD") : (a.step.counterHit && move.counterHitState) || move.hitState || a.step.env?.terminal || null;
        if (!state && move.onHit == null) {
          warnOnce(`state-${att.id}-${a.token}`, "RULE_UNDEFINED", loc, `${name(att)} ${a.token} has no hit state or hit advantage; set env.terminal on the step.`);
        }
        if (a.step.env?.wall) {
          if (!move.wall) {
            issue("error", "REQUIREMENT_UNMET", loc, `${a.token} can't wall splat: the kit gives it no wall interaction.`);
          } else {
            const w = wallHit(a.step.env.wall, loc);
            if (w === "splat") {
              state = "wallSplat";
              if (move.wall.range == null && rules.states.wallSplat?.carryRange == null) {
                issue("warning", "RULE_UNDEFINED", loc,
                  `Wall splat after a carry${move.carry ? ` (${move.carry} widths)` : ""}: the range gate for converting is undefined, so whether ${name(att)} can reach isn't checked.`);
              }
            } else if (w === "break") {
              state = "wallBreak";
            }
          }
        }
        if (state === "groundBounce") {
          const c = crack(a.step.env?.section, loc, `${a.token}'s ground bounce`);
          if (c === "crater") {
            result.push(`section ${a.step.env!.section} craters`);
            if (!rules.craterBounceStillBounces) state = "floorBreak";
          }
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
          result.push("Rebound available");
        }
        return;
      }
    }
  }

  // ---------- run ----------
  const reportRounds: Report["rounds"] = [];
  let pending: Attack | null = null;

  fight.rounds.forEach((round: Round, ri: number) => {
    const rloc: Loc = { round: ri + 1, roundName: round.name };
    if ((fight.roundMode ?? "phases") === "rounds" && ri > 0) {
      for (const f of Object.values(fighters))
        for (const [rid, def] of Object.entries(f.kit.resources ?? {})) if (def.resetsAtRoundStart) f.res[rid] = def.start ?? 0;
    }
    checkClaims(round.claims, rloc, "Round start");
    checkArenaClaims(round.arena, rloc);
    const rows: LedgerRow[] = [];

    for (const step of round.steps) {
      const loc: Loc = { ...rloc, step: step.n, actor: fighters[step.actor]?.kit.character ?? step.actor, input: step.input };
      const result: string[] = [];
      const actor = fighters[step.actor];
      if (!actor) {
        issue("error", "REQUIREMENT_UNMET", loc, `Actor "${step.actor}" isn't in this fight.`);
        continue;
      }
      const target = opponentOf(actor, step, loc);

      if (step.at != null && actor.adv !== step.at) {
        issue("error", "ADVANTAGE_MISMATCH", loc, `${name(actor)} claimed to act at ${fmt(step.at)}, computed ${actor.adv == null ? "unknown" : fmt(actor.adv)}.`);
      }

      // a pending attack must be resolved by the defender's next step
      if (pending && pending.attacker === actor) {
        issue("warning", "UNRESOLVED_ATTACK", loc, `${name(actor)}'s ${pending.token} from step ${pending.step.n} never resolved.`);
        pending = null;
      } else if (pending && !step.resolves && !step.interrupts) {
        issue("warning", "UNRESOLVED_ATTACK", loc, `${name(pending.attacker)}'s ${pending.token} from step ${pending.step.n} has no outcome and this step doesn't resolve it.`);
        pending = null;
      }

      if (actor.ko) issue("error", "REQUIREMENT_UNMET", loc, `${name(actor)} is KO'd and can't act.`);
      const stage = stageOf(actor);
      if (stage.cannotAct) issue("error", "REQUIREMENT_UNMET", loc, `${name(actor)} is in Collapse (Exhaustion 100) and can't act.`);

      actor.guarding = false;
      if (actor.vulnerable) actor.vulnerable = null; // acting means they're out of it

      let attack: Attack | null = null;
      const tokens = step.input.split(",").map(s => s.trim()).filter(Boolean);
      for (const token of tokens) {
        const mv = rules.movement[token];
        if (mv) {
          if (actor.bodiless) issue("error", "REQUIREMENT_UNMET", loc, `${name(actor)} is bodiless: only a respawn is possible.`);
          if (mv.exhaustion === "dash") { addExh(actor, rules.exhaustion.dash); }
          if (mv.guarding) actor.guarding = true;
          if (token !== "—" && token !== "guard" && actor.airborne) { actor.airborne = false; actor.airUsed = false; }
          continue;
        }
        const variants = actor.kit.moves.filter(m => m.input === token);
        if (variants.length === 0) {
          issue("error", "UNKNOWN_MOVE", loc, `${name(actor)} has no move "${token}" in the kit.`);
          continue;
        }
        const inTier = variants.filter(m => m.tier <= actor.tier);
        if (inTier.length === 0) {
          const need = Math.min(...variants.map(m => m.tier));
          issue("error", "REQUIREMENT_UNMET", loc, `${token} unlocks at Tier ${need}; ${name(actor)} is Tier ${actor.tier}.`);
          continue;
        }
        let move: Move | null = null;
        let firstFail: string | null = null;
        for (const m of inTier) {
          const reqs = [...(m.requires ?? [])];
          const needsBodiless = reqs.some(r => r.type === "bodiless");
          const fails = reqs.map(r => reqFailure(r, actor)).filter((x): x is string => !!x);
          if (actor.bodiless && !needsBodiless) fails.push(`${name(actor)} is bodiless`);
          if (fails.length === 0) { move = m; break; }
          firstFail ??= fails.join("; ");
        }
        if (!move) {
          issue("error", "REQUIREMENT_UNMET", loc, `${token}: ${firstFail}.`);
          continue;
        }
        for (const [rid, amt] of Object.entries(move.cost ?? {})) {
          const have = actor.res[rid] ?? 0;
          if (have < amt) issue("error", "RESOURCE_BELOW_COST", loc, `${token} costs ${amt} ${rid}; ${name(actor)} has ${have}.`);
          else actor.res[rid] = have - amt;
        }
        const startup = startupOf(move, actor);
        // air state
        const fx = move.effects ?? [];
        const isAir = (move.requires ?? []).some(r => r.type === "airborne");
        if (fx.includes("enterAir")) {
          if (actor.airborne && actor.airUsed) issue("error", "REQUIREMENT_UNMET", loc, `${token}: one Sky Step per airborne sequence; ${name(actor)} hasn't touched ground.`);
          actor.airborne = true; actor.airUsed = true;
        } else if (!isAir && move.kind !== "state" && actor.airborne) {
          actor.airborne = false; actor.airUsed = false; // implied landing
        }
        if (fx.includes("resetAirLimit")) actor.airUsed = false;
        if (fx.includes("respawn") && actor.kit.respawn) {
          actor.bodiless = false;
          actor.health = actor.kit.respawn.restores.health;
          warnOnce(`respawn-${actor.id}`, "RULE_UNDEFINED", loc, `What ${name(actor)}'s respawn restores besides health is undefined.`);
          result.push(`${name(actor)} respawns at ${actor.health}`);
        }
        if (move.kind === "state" && move.startup == null && !fx.includes("respawn")) {
          warnOnce(`frames-${actor.id}-${token}`, "RULE_UNDEFINED", loc, `${name(actor)} ${token} has no frame values defined.`);
        }
        if (fx.includes("enterAir") || move.kind === "state") {
          actor.last = { input: token, outcome: null };
          if (step.startup != null && tokens[tokens.length - 1] === token && startup != null && startup !== step.startup) {
            issue("error", "FRAME_MISMATCH", loc, `${token}: claimed ${step.startup}f, kit says ${startup}f.`);
          }
          result.push(token);
          continue;
        }
        if (move.kind === "movement") { result.push(token); continue; }
        if (!target) continue;
        attack = {
          attacker: actor, target, move, token, startup,
          recoveryPenalty: rules.recoveryPenaltyAffectsAdvantage ? stageOf(actor).recovery ?? 0 : 0,
          advAtStart: actor.adv, wasVulnerable: target.vulnerable ? { ...target.vulnerable } : null, step,
        };
        if (step.startup != null && startup != null && startup !== step.startup) {
          const mod = stageOf(actor).startup ? ` (${move.startup} base +${stageOf(actor).startup}f ${stageOf(actor).name})` : "";
          issue("error", "FRAME_MISMATCH", loc, `${token}: claimed ${step.startup}f startup, computed ${startup}f${mod}.`);
        }
        if (fx.includes("land") && !(step.outcome === "hit" && move.hitEffects?.includes("rebound"))) {
          actor.airborne = false; actor.airUsed = false;
        }
      }
      actor.lastPG = false;

      // resolve the opponent's pending attack
      if (step.resolves) {
        if (!pending) issue("error", "UNRESOLVED_ATTACK", loc, `Resolves "${step.resolves}", but there's no pending attack to resolve.`);
        else {
          applyOutcome(pending, step.resolves, loc, result);
          pending = null;
        }
      }
      if (step.interrupts) {
        if (!pending) issue("error", "UNRESOLVED_ATTACK", loc, `Interrupts, but there's no pending attack to interrupt.`);
        else if (!attack) issue("error", "REQUIREMENT_UNMET", loc, `Interrupts with no attack.`);
        else {
          const theirs = pending.startup;
          const behind = pending.advAtStart != null && pending.advAtStart < 0 ? -pending.advAtStart : 0;
          if (theirs != null && attack.startup != null && !(attack.startup < theirs + behind)) {
            issue("error", "REQUIREMENT_UNMET", loc,
              `${attack.token} (${attack.startup}f) can't interrupt ${pending.token} (${theirs}f at ${fmt(-behind)}): it lands on frame ${theirs + behind}.`);
          }
          applyOutcome(pending, "interrupted", loc, result);
          pending = null;
        }
      }

      if (attack) {
        if (step.outcome) applyOutcome(attack, step.outcome, loc, result);
        else if (!step.resolves) { pending = attack; result.push(`${attack.token} (${attack.startup ?? "?"}f) pending`); actor.last = { input: attack.token, outcome: null }; }
      } else if (step.outcome) {
        issue("error", "REQUIREMENT_UNMET", loc, `Step gives an outcome (${step.outcome}) but contains no attack.`);
      }
      if (step.resolves && !attack) actor.last = { input: tokens[tokens.length - 1] ?? "", outcome: null };
      if (step.resolves === "perfect-guard") actor.lastPG = true;

      applyArenaEvents(step, loc);

      // advantage claims after the step
      for (const [fid, v] of Object.entries(step.adv ?? {})) {
        const f = fighters[fid];
        if (!f) { issue("error", "ADVANTAGE_MISMATCH", loc, `Advantage claim for "${fid}", who isn't in this fight.`); continue; }
        if (f.adv !== v) {
          const why = attack && attack.attacker === f && attack.recoveryPenalty
            ? ` — ${stageOf(f).name} adds +${attack.recoveryPenalty}f recovery, which the claim leaves out` : "";
          issue("error", "ADVANTAGE_MISMATCH", loc, `${name(f)} claimed ${fmt(v)}, computed ${f.adv == null ? "unknown" : fmt(f.adv)}${why}.`);
        }
      }
      checkClaims(step.claims, loc, `Step ${step.n}`);
      checkArenaClaims(step.arena, loc);

      const snap: Record<string, FighterSnapshot> = {};
      for (const f of Object.values(fighters)) snap[f.id] = snapshot(f);
      rows.push({ round: ri + 1, step: step.n, actor: name(actor), input: step.input, result: result.join("; "), fighters: snap, arena: arenaSummary() });
    }
    if (pending) {
      issue("warning", "UNRESOLVED_ATTACK", rloc, `${name(pending.attacker)}'s ${pending.token} from step ${pending.step.n} never resolved by round end.`);
      pending = null;
    }
    reportRounds.push({ name: round.name, rows, end: round.end });
  });

  checkClaims(fight.final, { round: fight.rounds.length, roundName: "final" }, "Final");

  const final: Record<string, FighterSnapshot> = {};
  for (const f of Object.values(fighters)) final[f.id] = snapshot(f);
  return { fight: fight.title, pass: errors.length === 0, errors, warnings, rounds: reportRounds, final, arena };
}

function fmt(n: number): string { return n > 0 ? `+${n}` : n === 0 ? "±0" : `−${-n}`; }
