// Shapes for kits, fights and universal rules. SCHEMA.md documents them in prose.

export type Outcome = "hit" | "block" | "perfect-guard" | "whiff" | "absorbed" | "interrupted";

export type Startup = number | { ground?: number; air?: number } | null;

export type Requirement =
  | { type: "airborne" }
  | { type: "bodiless" }
  | { type: "afterHit"; input: string }
  | { type: "afterPerfectGuard" }
  | { type: "minResource"; resource: string; amount: number }
  | { type: "inState"; state: string };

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
  /** Counts as a grab on connect (throws always do). Drives "grab" resource events and inflicted stacks. */
  grab?: boolean;
  /** Only connects against an airborne target (Ἅρπαγος). */
  airTargetOnly?: boolean;
  /** Resource gained when the move connects, e.g. Kronus's Meter column. */
  onHitGain?: Record<string, number>;
  /** Cost overrides while the fighter is in a named state, e.g. Ἅρπαγος costs 20 in Seal. */
  stateCost?: Record<string, Record<string, number>>;
  /** The move has a cost Notion doesn't give a number for (e.g. "meter to enter"). */
  costUndefined?: string;
  /** Damage formula addition: + perUnit × resource consumed (Καταπίνω). */
  damagePerResource?: { resource: string; perUnit: number };
  provisional?: string[];
  notes?: string;
}

export type ResourceEvent = "hit" | "absorb" | "blocked" | "perfectGuarded" | "perfectGuard" | "grab" | `convert:${string}`;

export interface ResourceDef {
  /** The resource does nothing (no events, no costs) below this tier. */
  minTier?: number;
  min?: number | null;
  max?: number | null;
  start?: number;
  /** Change per event. hit/absorb/blocked/perfectGuarded/grab/convert:<state> are this fighter's attacks; perfectGuard is this fighter defending. */
  events?: Partial<Record<ResourceEvent, number>>;
  /** Event overrides while the fighter is in a named state. */
  eventsInState?: Record<string, Partial<Record<ResourceEvent, number>>>;
  /** Event values that are undefined in Notion (the validator warns when they would apply). */
  undefinedEvents?: ResourceEvent[];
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
  /** KO by hit count instead of health (wraiths: one conversion or two normals). */
  koByHits?: { conversion: number; normal: number; label?: string } | null;
  /** Named states a move can enter (Stormform, Seal). */
  states?: Record<string, KitState>;
  /** Stacking conditions this fighter puts on opponents (Χρόνος). */
  inflicts?: Inflict[];
  gaps?: string[];
  moves: Move[];
}

export interface KitState {
  name: string;
  /** Moves whose input starts with this prefix cost `amount` of `resource` while in the state. */
  costPerUse?: { prefix: string; resource: string; amount: number };
  /** The state ends when the resource drops below this. */
  exitBelow?: { resource: string; amount: number };
  /** Sustained drain. Steps carry no timing, so this is reported, not computed. */
  drainPerSecond?: { resource: string; amount: number };
  /** Area of effect: the move's step may list several targets. */
  aoe?: boolean;
  notes?: string;
}

export interface Inflict {
  key: string;
  label: string;
  on: "grab";
  amount: number;
  max: number;
  startupPerStack: number;
  /** Stacks count double while the inflicter is in this state. */
  doubledInState?: string;
  persistsThroughDeath?: boolean;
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
  movement: Record<string, { exhaustion?: "dash"; guarding?: boolean; rises?: boolean; landing?: boolean }>;
}

/** What a step or round says a fighter's ledger is. Any resource id is allowed as a key. */
export type FighterClaim = { health?: number; guard?: number; exhaustion?: number; condition?: string; state?: string; tier?: number; inState?: string; ko?: boolean } & Record<string, number | string | boolean | undefined>;

export interface SectionState { layer: number; cracks: number; state?: "intact" | "crater"; /** Wall ids created when this section craters: a list, or a map from the new layer to its list (default "<id>-lip"). */ lip?: string[] | Record<string, string[]> }
export interface WallState { state: "intact" | "marked" | "broken" }
export interface Arena {
  name?: string;
  strata: { layer: number; crackLimit: number }[];
  sections: Record<string, SectionState>;
  walls: Record<string, WallState>;
}

export interface ArenaEvent { type: "crack" | "wall"; section?: string; wall?: string; state?: WallState["state"] }

/** Things the choreography asserts happen that no move produces. Each is applied and reported as a warning. */
export type FightEvent =
  | { type: "ko"; fighters?: string[]; extra?: number; reason: string }
  | { type: "set"; fighter: string; values: Record<string, number>; reason: string }
  | { type: "exitState"; fighter: string; state: string; reason?: string }
  | { type: "tier"; fighter: string; tier: number; reason?: string }
  | { type: "note"; reason: string }
  | ArenaEvent;

export interface Step {
  n: number | string;
  /** Omit for a narration-only step (e.g. "Hades: every wraith freezes"). */
  actor?: string;
  /** Who the actor's attack is aimed at. Defaults to the only opponent outside the actor's group. */
  target?: string;
  /** Area hit: several named targets, plus `extraTargets` unnamed ones ("and three more"). */
  targets?: string[];
  extraTargets?: number;
  /** "empty": the input is expected NOT to exist (an empty slot pressed on purpose). */
  expect?: "empty";
  /** With `resolves`: whose pending attack this step settles. Defaults to the actor's own, then the one aimed at the actor. */
  resolvesFor?: string;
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
  events?: FightEvent[];
  /** Marks a step whose input was inferred from prose rather than read from a beat table. */
  inferred?: boolean;
  note?: string;
}

export interface Round {
  name: string;
  /** Applied before the round's claims: rebuilds, recovery budgets. Reported as warnings. */
  sets?: Record<string, Record<string, number>>;
  setReason?: string;
  claims?: Record<string, FighterClaim>;
  arena?: Record<string, Partial<SectionState> | Partial<WallState>>;
  steps: Step[];
  end?: string;
}

export interface FighterEntry {
  id: string;
  /** Display name (defaults to the kit's character, or the id for counted fighters). */
  name?: string;
  kit: string | Kit;
  tier: number;
  /** Expands into id1..idN (a mob). */
  count?: number;
  /** Fighters in the same group are summarised together and never target each other by default. */
  group?: string;
  /** Fight-specific resources (e.g. a lifetime unlock counter), merged over the kit's. */
  resources?: Record<string, ResourceDef>;
  /** Tier up automatically when a resource reaches a value. */
  tierUp?: { resource: string; at: number; tier: number };
  start: { health: number; guard: number; exhaustion: number; resources?: Record<string, number>; conditions?: string[] };
}

export interface Fight {
  schemaVersion: 1;
  id: string;
  title: string;
  no?: number;
  status: "from-notion" | "DRAFT" | "test";
  source?: { page: string; url?: string; edited?: string; outcome?: string };
  /** Shown at the top of reports for DRAFT fixtures. */
  draftNote?: string;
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
  /** The step's input was inferred from prose, so the problem may be in the transcription. */
  inferred?: boolean;
  message: string;
}

export interface FighterSnapshot {
  name: string;
  group?: string;
  tier: number;
  ko: boolean;
  inStates: string[];
  stacks: Record<string, number>;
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
  inferred?: boolean;
  input: string;
  result: string;
  note?: string;
  fighters: Record<string, FighterSnapshot>;
  arena: string;
}

export interface Report {
  fight: string;
  pass: boolean;
  errors: Issue[];
  warnings: Issue[];
  rounds: { name: string; rows: LedgerRow[]; end?: string; startArena: string }[];
  start: Record<string, FighterSnapshot>;
  final: Record<string, FighterSnapshot>;
  arena: Arena;
}
