// Shapes for kits, fights and universal rules. SCHEMA.md documents them in prose.

export type Outcome = "hit" | "block" | "perfect-guard" | "whiff" | "absorbed" | "interrupted";

export type Startup = number | { ground?: number; air?: number } | null;

export type Requirement =
  | { type: "airborne" }
  | { type: "bodiless" }
  | { type: "afterHit"; input: string }
  | { type: "afterPerfectGuard" }
  | { type: "minResource"; resource: string; amount: number };

export interface Move {
  input: string;
  name?: string;
  tier: number;
  kind: "strike" | "throw" | "parry" | "movement" | "state";
  startup?: Startup;
  onBlock?: number | null;
  onHit?: number | null;
  hitState?: string | null;
  counterHitState?: string | null;
  damage?: number | null;
  guardDamage?: number | null;
  armour?: [number, number] | null;
  evasive?: [number, number] | null;
  carry?: number | null;
  wall?: { range: number | null } | null;
  landing?: number | null;
  whiffRecovery?: number | null;
  requires?: Requirement[];
  cost?: Record<string, number>;
  effects?: string[];
  hitEffects?: string[];
  provisional?: string[];
  notes?: string;
}

export interface ResourceDef {
  min?: number | null;
  max?: number | null;
  start?: number;
  events?: Partial<Record<"hit" | "absorb" | "blocked" | "perfectGuarded", number>>;
  decay?: { afterFrames: number; everyFrames: number; amount: number } | null;
  resetsAtRoundStart?: boolean;
}

export interface Layer {
  level: number;
  resource: string;
  threshold: number;
  minTier: number;
  damageBonus: number;
  armourRemovedFrom: string[];
}

export interface Kit {
  schemaVersion: 1;
  id: string;
  character: string;
  status: "from-notion" | "DRAFT" | "test";
  source?: { page: string; url?: string; edited?: string };
  damageModel?: string;
  health: { max: number };
  guard: { max: number };
  resources?: Record<string, ResourceDef>;
  layers?: Layer[];
  respawn?: { minTier: number; input: string; restores: { health: number } } | null;
  gaps?: string[];
  moves: Move[];
}

export interface StateRule { window: number | null; convertible: boolean; rangeGated?: boolean; carryRange?: number | null }

export interface Stage { name: string; min: number; recovery?: number; startup?: number; condition?: boolean; cannotAct?: boolean }

export interface Rules {
  schemaVersion: 1;
  source?: { page: string; url?: string; edited?: string };
  conversionMultiplier: number;
  states: Record<string, StateRule>;
  terminal: Record<string, { advantage: number; quickRise?: boolean }>;
  perfectGuard: { windowFrames: number; guardDamage: number; advantage: "asBlock"; worksOnThrows: boolean; provisional?: string[] };
  guardBreak: { state: string; refill: number; refillSource?: string };
  guardRegenPerSecond: number | null;
  craterBounceStillBounces: boolean;
  recoveryPenaltyAffectsAdvantage: boolean;
  exhaustion: { whiff: number; blocked: number; dash: number; restFrames: number; restDrainPerSecond: number; stages: Stage[] };
  movement: Record<string, { exhaustion?: "dash"; guarding?: boolean; rises?: boolean }>;
}

/** What a step or round says a fighter's ledger is. Any resource id is allowed as a key. */
export type FighterClaim = { health?: number; guard?: number; exhaustion?: number; condition?: string; state?: string } & Record<string, number | string | undefined>;

export interface SectionState { layer: number; cracks: number; state?: "intact" | "crater" }
export interface WallState { state: "intact" | "marked" | "broken" }
export interface Arena {
  name?: string;
  strata: { layer: number; crackLimit: number }[];
  sections: Record<string, SectionState>;
  walls: Record<string, WallState>;
}

export interface ArenaEvent { type: "crack" | "wall"; section?: string; wall?: string; state?: WallState["state"] }

export interface Step {
  n: number | string;
  actor: string;
  /** Who the actor's attack is aimed at. Defaults to the only other fighter. */
  target?: string;
  input: string;
  startup?: number;
  at?: number;
  outcome?: Outcome;
  resolves?: Outcome;
  interrupts?: boolean;
  conversion?: boolean;
  counterHit?: boolean;
  env?: { section?: string; wall?: string; terminal?: string };
  adv?: Record<string, number>;
  claims?: Record<string, FighterClaim>;
  arena?: Record<string, Partial<SectionState> | Partial<WallState>>;
  arenaEvents?: ArenaEvent[];
  note?: string;
}

export interface Round {
  name: string;
  claims?: Record<string, FighterClaim>;
  arena?: Record<string, Partial<SectionState> | Partial<WallState>>;
  steps: Step[];
  end?: string;
}

export interface FighterEntry {
  id: string;
  kit: string | Kit;
  tier: number;
  start: { health: number; guard: number; exhaustion: number; resources?: Record<string, number>; conditions?: string[] };
}

export interface Fight {
  schemaVersion: 1;
  id: string;
  title: string;
  no?: number;
  status: "from-notion" | "DRAFT" | "test";
  source?: { page: string; url?: string; edited?: string; outcome?: string };
  rules?: string | Rules;
  /** "phases": rounds are beats of one continuous encounter (nothing resets). "rounds": game rounds (per-round resources reset). */
  roundMode?: "phases" | "rounds";
  fighters: FighterEntry[];
  arena: Arena;
  rounds: Round[];
  final?: Record<string, FighterClaim>;
}

export type IssueCode =
  | "UNKNOWN_MOVE"
  | "RESOURCE_BELOW_COST"
  | "REQUIREMENT_UNMET"
  | "ARENA_CONTRADICTION"
  | "FRAME_MISMATCH"
  | "ADVANTAGE_MISMATCH"
  | "LEDGER_MISMATCH"
  | "WINDOW_MISS"
  | "UNRESOLVED_ATTACK"
  | "RULE_UNDEFINED"
  | "UNTIMED";

export interface Issue {
  severity: "error" | "warning";
  code: IssueCode;
  round: number; // 1-based; 0 = fight-level
  roundName?: string;
  step?: number | string;
  actor?: string;
  input?: string;
  message: string;
}

export interface FighterSnapshot {
  health: number;
  guard: number;
  exhaustion: number;
  resources: Record<string, number>;
  layer: number;
  conditions: string[];
  state: string | null;
  adv: number | null;
}

export interface LedgerRow {
  round: number;
  step: number | string;
  actor: string;
  input: string;
  result: string;
  fighters: Record<string, FighterSnapshot>;
  arena: string;
}

export interface Report {
  fight: string;
  pass: boolean;
  errors: Issue[];
  warnings: Issue[];
  rounds: { name: string; rows: LedgerRow[]; end?: string }[];
  final: Record<string, FighterSnapshot>;
  arena: Arena;
}
