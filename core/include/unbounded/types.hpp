#pragma once
// Kits, fights, rules and reports as typed structs. SCHEMA.md documents the JSON forms; the io library
// converts between the two. Nothing in the core knows about JSON, Notion, Unreal or the UI.
//
// C++ notes for a .NET reader:
// - Every struct here is a plain value type (like a C# struct or record). Copying copies everything;
//   there are no hidden references, no shared ownership and no garbage collector to think about.
// - std::optional<T> is Nullable<T>, and also stands in for "the key was missing" in the JSON.
// - OrderedMap/OrderedSet (ordered.hpp) keep insertion order, like JS objects and Sets.

#include <optional>
#include <string>
#include <variant>
#include <vector>

#include "unbounded/fixed.hpp"
#include "unbounded/movement.hpp"
#include "unbounded/ordered.hpp"

namespace ub {

enum class Outcome { Hit, Block, PerfectGuard, Whiff, Absorbed, Interrupted, Clash, Broken };

// ---------- kits ----------

struct Startup {
  enum class Kind { None, Number, Split } kind = Kind::None;  // None = missing or null
  Int value = 0;
  std::optional<Int> ground, air;
};

struct Requirement {
  enum class Type { Airborne, Bodiless, AfterHit, AfterPerfectGuard, MinResource, InState } type{};
  std::string input;     // AfterHit
  std::string resource;  // MinResource
  Int amount = 0;        // MinResource
  std::string state;     // InState
};

struct WallSpec { std::optional<Fixed> range; };
struct DamagePerResource { std::string resource; Fixed perUnit; };

struct Move {
  std::string input;
  std::optional<std::string> name;
  Int tier = 0;
  std::string kind;  // strike | throw | parry | movement | state
  Startup startup;
  std::optional<Int> onBlock, onHit;
  std::optional<std::string> hitState, counterHitState;
  std::optional<Int> damage, guardDamage;
  std::optional<Fixed> carry;
  std::optional<WallSpec> wall;
  std::optional<Int> landing;
  std::optional<Int> recovery, whiffRecovery;  // clock: frames after the active frames (whiff: kit value if given)
  std::optional<Int> advantage;  // state moves: the actor's frame advantage once it resolves (e.g. Rebound +20)
  std::vector<Requirement> requirements;  // "requires" in JSON (a C++20 keyword)
  OrderedMap<Int> cost;
  std::vector<std::string> effects, hitEffects;
  std::optional<bool> grab;
  bool airTargetOnly = false;
  std::optional<OrderedMap<Int>> onHitGain;
  OrderedMap<OrderedMap<Int>> stateCost;
  std::optional<std::string> costUndefined;
  std::optional<DamagePerResource> damagePerResource;
  // §6a (multi-fighter): conditions, drains, conditional hit states.
  std::optional<std::string> hitStateIfConditioned;  // Error Compounded: this state if the target holds any condition
  struct Drain { Int resource = 0, guardPercent = 0; std::optional<std::string> doubledUnder; };
  std::optional<Drain> drain;  // on hit: takes the target's special resource, or a % of guard max if they have none
  struct StackBonus { std::string inflict; Int active = 0; std::optional<std::string> hitState; Fixed multiplier; };
  std::optional<StackBonus> stackBonus;  // Ζυγός: at N active stacks on the hit body, a new state and multiplier
  std::optional<std::string> appliesOnHit;  // a condition placed on hit, e.g. "Numb:arms"
  // Phase 3 (2026-12-20): distance, oki and throw breaks.
  std::optional<Int> reach;          // centre-to-centre mm, overriding the light/heavy/throw reach
  bool hitsGrounded = false;         // can hit a downed fighter (beside the rules' ground-hit inputs)
  bool unbreakable = false;          // a throw nobody can break
  std::optional<std::string> breakInput;  // the button that breaks this throw (default: its own buttons)
  // Archetype testing (2026-12-21): what the move is for (poke, launcher, throw…). Empty: derived from
  // its frames and hit state (see deriveRoles in validator.hpp).
  std::vector<std::string> roles;
  // Frames of the move's own startup (1 = its first frame) that absorb a hit (Power Crush) or evade one.
  std::optional<std::pair<Int, Int>> armour, evasive;
  std::optional<bool> tracks;  // follows a sidestep (homing); unset: rules.tracking.roles decides
  // Parries (Jacob, 2026-12-21). What the strike is: limb (punch, kick…) and height (high, mid, low).
  std::optional<std::string> limb, height;
  // A parry catches a strike that reaches the parrier and lands inside its catch window, which
  // opens on its startup and lasts catchWindow frames (unset: rules.parry.catchWindow). Written
  // fights time their parries, so the window only binds the AI's blind guesses. With
  // catchRange, only strikes thrown from that close (mm, centre to centre) are caught; unset, any
  // strike that reaches is (Jacob: the default). `catches` limits it to those limbs or heights.
  std::optional<Int> catchWindow, catchRange;
  std::vector<std::string> catchLimbs, catchHeights;
  // Seasons and seeds (Demeter, 2026-12-28).
  bool downedOnly = false;   // only against a downed fighter (Fallow Reap)
  bool behindOnly = false;   // only from behind (Harvest Claim)
  Int seedBonus = 0;         // Θερισμός: consumes every seed in the arc, + this much damage for each
  Int witheredBonus = 0;     // extra damage against a Withered target
  // Hermes (2026-12-28). Teleport: Fleet Revision. `startup` frames can be hit, then `gone` frames
  // can't, then `arrival` frames of recovery (`arrivalRead` on a read). Distances in mm; no
  // `behindWithin` means it moves away.
  struct Teleport { Int gone = 0, arrival = 0, arrivalRead = 0, distance = 0, exhaustion = 0; std::optional<Int> behindWithin; };
  std::optional<Teleport> teleport;
  // A cancel into a dash on contact (hit, block or Perfect Guard, never on whiff): closes `forward`
  // mm and costs `exhaustion`. The variant's onBlock and onHit already include the cancel.
  struct OnContact { Int forward = 0, exhaustion = 0; };
  std::optional<OnContact> onContact;
  std::optional<std::string> hitStateIfEvaded;  // this state if the move's evasive frames dodged an attack (Hermes b+2)
  bool endsBehind = false;                      // on hit, the attacker finishes behind the target

  bool hasEffect(std::string_view e) const {
    for (const auto& x : effects) if (x == e) return true;
    return false;
  }
  bool hasHitEffect(std::string_view e) const {
    for (const auto& x : hitEffects) if (x == e) return true;
    return false;
  }
};

struct Decay { Int afterFrames = 0, everyFrames = 0, amount = 0; };

struct ResourceDef {
  std::optional<Int> minTier, min, max, start;
  OrderedMap<Int> events;                       // hit, absorb, blocked, perfectGuarded, perfectGuard, grab, convert:<state>
  OrderedMap<OrderedMap<Int>> eventsInState;
  std::vector<std::string> undefinedEvents;
  std::optional<Decay> decay;
  bool resetsAtRoundStart = false;
  std::optional<Int> blockedPercentOfHit;  // a blocked move pays this % of its on-hit gain (Kronus: 50)
  std::optional<Int> damageTakenPer;       // +1 for every this-many health lost (Kronus gauge: 3)
};

struct Layer {
  Int level = 0;
  std::string resource;
  Int threshold = 0;
  Int minTier = 0;
  Fixed damageBonus;
  std::vector<std::string> armourRemovedFrom;
};

struct Respawn { Int minTier = 0; std::string input; Int restoresHealth = 0; std::optional<Int> restoresGuard, restoresExhaustion; };
struct KoByHits { Int conversion = 0, normal = 0; std::optional<std::string> label; };

struct KitState {
  struct CostPerUse { std::string prefix, resource; Int amount = 0; };
  struct ResourceAmount { std::string resource; Int amount = 0; };
  std::string name;
  std::optional<CostPerUse> costPerUse;
  std::optional<ResourceAmount> exitBelow, drainPerSecond;
  bool aoe = false;
  // Moves this state enhances, by input: damage % and whether a hit counts as a conversion for
  // hit-count KOs (Stormform's R1→d+2 disperses a wraith outright; its R1→2 only launches).
  struct Enhance { Int damagePercent = 100; bool koAsConversion = false; };
  OrderedMap<Enhance> enhances;
  // Stances (Leonidas's Hold): a time limit, what ends it, and what blocking in it does.
  std::optional<Int> maxFrames;
  bool endsOnMovement = false;
  std::vector<std::string> endsOnHitStates;  // e.g. "launch"
  bool reflectGuardOnBlock = false;          // a strike blocked in the stance deals its guard damage back to the attacker
  bool guarding = false;                     // the fighter blocks while in it
  std::optional<Int> exhaustionPerSecond;    // timed on the clock
  bool blocksFree = false;       // blocking a strike in it costs no guard (Hold: Leonidas's Move Grid)
};

struct Inflict {
  std::string key, label, on;  // on: "grab" or "hit"
  Int amount = 0, max = 0, startupPerStack = 0;
  std::optional<std::string> doubledInState;
  std::vector<std::string> inputs;      // on "hit": only these inputs place it (empty = any)
  bool dormant = false;                 // new stacks are dormant until an `activate:<key>` move (Burden)
  bool clearsWhenSourceHit = false;     // the placer is hit while any stack is active: every stack, everywhere, is lost
  std::optional<Int> dormantClearFrames;  // dormant stacks clear after this long without the holder being hit
  bool countsAsCondition = false;       // counts as one distinct condition (Burden)
};

// Penia's Στέρηση: when this fighter is hit, the attacker loses resource (or % guard).
struct WhenHit { Move::Drain drain; std::string name; };
struct Zone { std::string name; Int frames = 0, guardPercentPerSecond = 0, widths = 0; };
struct Citation { Int frames = 0; Int amount = 1; bool doubledIfConditioned = false; };
struct NoRest { std::string name; Int exchanges = 0; };

// Demeter's year. The current season is one of the kit's states, so moves ask for it with `inState`.
// A seed bursts as the season it bursts in, not the one it was planted in.
struct SeedBurst {
  Int minTier = 0;                       // below this tier the season's burst does nothing
  Int damage = 0, guardDamage = 0;       // thorns
  Int heal = 0, guardHeal = 0;           // bloom: whoever it's in or under, friend or enemy
};
struct Season { std::string id; Int minTier = 0; SeedBurst burst; };
struct Cycle {
  std::vector<Season> seasons;           // in order; the first is where every match starts
  Int guardCost = 0, exhaustion = 0;     // per turn
  Int seedCap = 0, armFrames = 0, floorFrames = 0, bodyFrames = 0;
  Int fuseFrames = 0;                    // from being set off to bursting: a step that clears it sooner is safe
  std::string dormantIn;                 // floor seeds don't burst on contact in this season (Spring)
  Int persistTier = 0;                   // from here floor seeds survive a turn and go live (Σπορά)
};

struct Mimesis { std::string input; Int startupPenalty = 0; bool onWhiffPunish = true, onPerfectGuard = true; };

struct Kit {
  std::string id, character, status;
  Int healthMax = 0, guardMax = 0;
  OrderedMap<ResourceDef> resources;
  std::vector<Layer> layers;
  std::optional<Respawn> respawn;
  std::optional<KoByHits> koByHits;
  std::optional<Mimesis> mimesis;  // Zelus: stores an opponent's move and plays it back (Μίμησις)
  std::optional<WhenHit> whenHit;  // Penia: Στέρηση
  OrderedMap<Zone> zones;          // Penia: Κενό, placed by `zone:<id>`
  std::optional<Citation> citation;  // Momus: the Citation (`cite`) and Σφάλμα
  std::optional<NoRest> noRest;    // Ponos: Εξάντληση
  std::optional<Cycle> cycle;      // Demeter: the Bloom Cycle and her seeds
  OrderedMap<KitState> states;
  std::vector<Inflict> inflicts;
  std::vector<Move> moves;
  MovementRatings movement;  // Notion lever ratings; missing levers are 5 (baseline)
  // Tier rewrites of the lever ratings (Zeus Tier 3 Ἐλευθερία): applied in order when the fighter's tier ≥ minTier.
  std::vector<std::pair<Int, OrderedMap<Int>>> movementTiers;
  // The intended playstyle archetypes from Notion's System Archetype Context, primary first
  // (e.g. "whiff-punisher", "fundamentalist"). Archetype testing checks the kit plays best as these.
  std::vector<std::string> archetypes;
  // Systems the player has to manage that the other fields can't show (Demeter's seasons and seeds),
  // with the tier each arrives at. Only MES reads them, for its complexity allowance.
  struct System { std::string name; Int tier = 0; };
  std::vector<System> systems;
};

// ---------- rules ----------

struct StateRule { std::optional<Int> window; bool convertible = false; std::optional<bool> rangeGated; std::optional<Fixed> carryRange;
  // Frames of the window left once the attacker has recovered. Unset: the whole window (the check so far).
  std::optional<Int> followUpFrames; };
struct Terminal { Int advantage = 0; bool quickRise = false; };
struct Stage { std::string name; Int min = 0; std::optional<Int> recovery, startup; bool cannotAct = false; };
struct Movement {
  bool dash = false, guarding = false, landing = false;
  bool moves = false;  // the fighter changes position (walks, sidesteps, dashes): clears Εξάντληση
  std::string travel;  // "forward", "back" or "lateral": how the 1-D gap changes
  std::optional<Int> distance;  // mm travelled, overriding walk speed × frames or the dash's distance
  bool falls = false;      // the end of an unconverted launch: downed (soft KD)
  bool keepsDown = false;  // a downed fighter stays down (oki)
  // Clock: how long the token takes. `framesFrom` names a derived burst move instead
  // (forwardDash, backDash, sidestep), so each character's dash length comes from its ratings.
  std::optional<Int> frames;
  std::string framesFrom;
};

// The beat clock (Phase 2). Steps carry no frame timing, so every beat's length comes from these
// defaults plus kit data. All provisional until Jacob tunes them.
struct Clock {
  bool defined = false, provisional = true;
  Int activeFrames = 0;                // frames an attack is active, between startup and recovery
  OrderedMap<Int> recovery;            // by move kind (strike, throw, parry): frames after the active frames
  Int stateMoveFrames = 0;             // a state move with no startup (Rebound)
  Int haltedFrames = 0;                // Collapse: frames on one knee
  Int collapseReturnsTo = 0;           // Exhaustion after Collapse
  bool neutralOnly = false;            // rest and guard regen pay out only on neutral beats (Jacob, 2026-12-19)
};

// Conditions as data (💥 Combat State System → Conditions). The engine knows each flag's meaning.
struct ConditionRule {
  bool doublesNext = false;          // Want: the next condition applied is doubled, then this is spent
  std::optional<std::string> placedOn;  // "deficit" (Want)
  Int needsConditions = 0;           // Shame: lands only on this many distinct conditions
  std::vector<std::string> disables; // move kinds ("parry"), "perfectGuard", or "limb" (Numb: its variant's inputs)
  bool clearsOnCleanHit = false;     // Shame
  bool clearsWhenFull = false;       // Want: the deficit resource refills
  bool clearsOnUse = false;          // Numb: the first disabled use
  bool clearsAtRoundEnd = false;     // Indicted
  Int recoveryPerStack = 0;          // Indicted
  std::optional<Int> frames;         // Numb: 120f
  Int healthPerSecond = 0;           // Wither: health lost per second, per stack
  Int lastsFrames = 0;               // Wither: 180f from the last time it was placed
};

struct ThrowBreak { Int earliest = 6, latest = 20, neutral = 12; bool mustMatch = true; };
struct Rules {
  std::optional<ThrowBreak> throwBreak;
  std::optional<Int> parryCatchWindow;  // rules.parry.catchWindow: for parries that don't give one (provisional)
  // Tracking: moves with any of these roles follow a sidestep unless the kit says `tracks: false`.
  std::vector<std::string> trackingRoles;  // breaking a throw: a break on `neutral` is 0/0; earlier is plus for the breaker
  std::optional<Int> clashExhaustion;    // both attackers pay this when their attacks clash
  std::vector<std::string> groundHitInputs;  // input prefixes that hit a downed fighter (oki)
  std::optional<Int> roundFrames;  // match.roundFrames: a round's time limit (Phase 3, provisional)
  std::optional<Int> startDistance;  // match.startDistance: the gap at the bell, mm (provisional)
  OrderedMap<ConditionRule> conditions;
  std::vector<std::string> conditionCountExcludes;  // Winded and Collapse aren't conditions; Spent is
  bool damageRoundsDown = false;  // Jacob, 2026-12-19: damage rounds down (31.5 → 31); default rounds halves up
  Fixed conversionMultiplier;
  OrderedMap<StateRule> states;
  OrderedMap<Terminal> terminal;
  Int perfectGuardDamage = 0;
  // Playing the defence with timed and repeated presses (Jacob, 2026-12-28).
  struct Presses {
    Int hitPressPercent = 0;       // any fighter: a press timed to the frame a strike lands gets back this % of its damage
    Int mashFrames = 0;            // frames a press takes off a stagger. Buttons pressed on the same frame count once
  };
  std::optional<Presses> presses;
  std::string guardBreakState;
  Int guardBreakRefill = 0;
  std::optional<Int> guardRegenPerSecond;
  bool craterBounceStillBounces = false;
  bool recoveryPenaltyAffectsAdvantage = false;
  struct Exhaustion { Int whiff = 0, blocked = 0, dash = 0, restFrames = 0, restDrainPerSecond = 0; std::optional<Int> interrupted, parried; std::vector<Stage> stages; } exhaustion;
  OrderedMap<Movement> movement;
  // Between rounds: recovery is skill-based (a choreography input), capped here.
  std::optional<Int> recoveryHealthCap;     // health a fighter can recover between rounds
  std::optional<Int> recoveryLimbCap;       // when recovery targets one limb (limbs aren't modelled yet)
  std::optional<Int> guardRegenAfterFrames; // guard regen starts after this long without blocking…
  std::optional<Int> armourDamagePercent;   // share of a hit's damage taken through armour
  bool armourDamageRecoverable = false;
  bool armourProvisional = false, guardRegenProvisional = false;
  bool multipleAttackersIndependent = false;  // every attack resolves on its own frames; no cap
  MovementBaseline movementBaseline;  // "space" in the rules file
  bool movementProvisional = true;
  Clock clock;
};

// ---------- arena ----------
// Report JSON must reproduce the input's key order, including keys the validator doesn't use, so each
// arena object remembers its own key order and keeps unknown keys as opaque JSON text.

struct KeyOrder {
  std::vector<std::string> keys;                              // keys in input order
  std::vector<std::pair<std::string, std::string>> unknown;  // key → raw JSON text
};

struct Lip {
  enum class Kind { None, List, ByLayer } kind = Kind::None;
  std::vector<std::string> list;
  OrderedMap<std::vector<std::string>> byLayer;
};

struct Stratum { Int layer = 0, crackLimit = 0; KeyOrder order; };
struct Section { Int layer = 0, cracks = 0; std::optional<std::string> state; Lip lip; KeyOrder order; };
struct Wall { std::string state = "intact"; KeyOrder order; };

struct Arena {
  std::optional<std::string> name;
  std::vector<Stratum> strata;
  OrderedMap<Section> sections;
  OrderedMap<Wall> walls;
  bool hasWalls = false;  // the input had a "walls" key (otherwise it's added at the end, as `??=` does)
  KeyOrder order;
};

// ---------- fights ----------

// A claimed value. Claims compare by strict equality, so the JSON type matters.
struct Value {
  enum class Kind { Number, String, Bool, Null, Other } kind = Kind::Null;
  Int number = 0;
  std::string text;  // String: the string. Other: how JS String() would print it.
  bool flag = false;
};

using FighterClaim = OrderedMap<Value>;
using Claims = OrderedMap<FighterClaim>;
using ArenaClaims = OrderedMap<OrderedMap<Value>>;

using StepN = std::variant<Int, std::string>;

struct FightEvent {
  std::string type;  // ko | set | exitState | tier | note | crack | wall
  std::vector<std::string> fighters;
  std::optional<Int> extra;
  std::string reason;
  std::string fighter;
  OrderedMap<Int> values;
  std::string state;
  Int tier = 0;
  std::optional<std::string> section, wall, wallState;
  std::optional<Int> amount;  // zoneTick: guard lost to a zone this beat (untimed only; the clock computes it)
};

struct Env { std::optional<std::string> section, wall, terminal; };

struct Step {
  StepN n;
  std::optional<std::string> actor, target;
  std::optional<std::vector<std::string>> targets;
  std::optional<Int> extraTargets;
  bool expectEmpty = false;
  std::optional<std::string> resolvesFor;
  std::string input;
  std::optional<Int> startup, at;
  std::optional<Outcome> outcome, resolves;
  bool interrupts = false, conversion = false, counterHit = false;
  Int mash = 0;             // frames with a press, before this attack landed (several buttons on one frame count once)
  bool overpress = false;   // the masher was still pressing when they recovered: an attack comes out and leaves them open
  bool timedBlock = false;  // the staggered target blocked on the exact frame
  bool hitPress = false;    // the target pressed on the exact frame this strike landed
  std::optional<Env> env;
  OrderedMap<Int> adv;
  std::optional<Claims> claims;
  std::optional<ArenaClaims> arena;
  std::optional<std::vector<FightEvent>> arenaEvents, events;
  std::optional<bool> inferred;
  std::optional<std::string> note;
  // §6a
  bool fromBehind = false;   // outside the defender's front arc: guard, Perfect Guard and parry don't cover it
  bool bodyBlock = false;    // the actor steps into the resolved attack's path and takes it (bodies block)
  OrderedMap<OrderedMap<std::optional<Int>>> advVs;  // per-pair advantage claims: fighter → opponent → value (null = none)
  std::optional<Int> breakFrame;         // outcome "broken": the frame the throw was broken on
  std::optional<std::string> breakInput; // and the button used (default: the right one)
  std::optional<Int> wait;               // the actor holds for this many frames (clock)
  std::optional<Int> delay;  // a teleport: frames after the evaded attack starts (default: timed for the read)
};

struct Round {
  std::string name;
  std::optional<OrderedMap<OrderedMap<Int>>> sets;
  std::optional<std::string> setReason;
  std::optional<Claims> claims;
  std::optional<ArenaClaims> arena;
  std::vector<Step> steps;
  std::optional<std::string> end;
};

struct TierUp { std::string resource; Int at = 0, tier = 0; };

struct FighterEntry {
  std::string id;
  std::optional<std::string> name;
  Int tier = 0;
  std::optional<Int> count;
  std::optional<std::string> group;
  OrderedMap<ResourceDef> resources;
  std::optional<TierUp> tierUp;
  struct Start { Int health = 0, guard = 0, exhaustion = 0; OrderedMap<Int> resources; std::vector<std::string> conditions; bool present = true; } start;
};

struct Fight {
  std::string id, title, status;
  std::optional<Int> no;
  std::optional<std::string> sourceUrl, sourceOutcome, draftNote;
  std::string roundMode = "phases";
  bool perPairAdvantage = false;  // "advantage": "perPair" — advantage is stored per (attacker, defender)
  std::optional<Int> distance;    // 1-D distance on: the starting gap between opponents, mm centre-to-centre
  std::optional<Int> arenaLength; // 1v1 with distance: edge to edge, mm. Fighters start in the middle. Unset: no edge
  std::vector<FighterEntry> fighters;
  Arena arena;
  std::vector<Round> rounds;
  std::optional<Claims> final;
};

// ---------- report ----------

enum class IssueCode {
  UNKNOWN_MOVE, RESOURCE_BELOW_COST, REQUIREMENT_UNMET, ARENA_CONTRADICTION, FRAME_MISMATCH,
  ADVANTAGE_MISMATCH, LEDGER_MISMATCH, WINDOW_MISS, UNRESOLVED_ATTACK, RULE_UNDEFINED, UNTIMED,
  PROVISIONAL,  // warning: a computed check leaned on provisional numbers
};
const char* issueCodeName(IssueCode c);

struct Issue {
  bool error = false;
  IssueCode code{};
  Int round = 0;  // 1-based; 0 = fight-level
  std::string roundName;
  std::optional<StepN> step;
  std::optional<std::string> actor, input;
  bool inferred = false;
  std::string message;
};

struct Snapshot {
  std::string name;
  std::optional<std::string> group;
  Int tier = 0;
  bool ko = false;
  std::vector<std::string> inStates;
  OrderedMap<Int> stacks;
  Int health = 0, guard = 0, exhaustion = 0;
  OrderedMap<Int> resources;
  Int layer = 0;
  std::vector<std::string> conditions;
  std::optional<std::string> state;
  std::optional<Int> adv;
  OrderedMap<Int> advVs;           // per-pair fights only
  OrderedMap<Int> distVs;          // 1-D distance fights only: mm to each opponent
  std::vector<std::string> marks;  // non-condition marks: Citation, zones, Εξάντληση (only written when present)
};

struct LedgerRow {
  Int round = 0;
  StepN step;
  std::string actor, input, result;
  std::optional<std::string> note;
  std::optional<bool> inferred;
  std::optional<Int> frame;  // clock only: the frame the step starts on
  OrderedMap<Snapshot> fighters;
  std::string arena;
};

struct ReportRound { std::string name; std::vector<LedgerRow> rows; std::optional<std::string> end; std::string startArena; };

struct Report {
  std::string fight;
  bool pass = false;
  std::vector<Issue> errors, warnings;
  std::vector<ReportRound> rounds;
  OrderedMap<Snapshot> start, final;
  Arena arena;
};

std::string stepText(const StepN& n);

}  // namespace ub
