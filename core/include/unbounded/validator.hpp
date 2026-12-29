#pragma once
#include <memory>

#include "unbounded/types.hpp"

namespace ub {

struct RunOptions {
  bool checkClaims = true;  // false: claims, `at`, `adv` and startup values are ignored (run forward)
  bool clock = false;       // advance a frame clock beat by beat and apply the time-based rules
  bool ledger = true;       // false: keep only each round's latest row (Phase 4 batch runs); issues still collected
};

// Runs a choreographed fight forward from its inputs against the fighters' kits and the universal
// rules, and (by default) checks every claim against what it computed.
// Pure: no I/O, no globals, no floating point. `kits` is keyed by fighter-entry id.
// Same inputs give the same report on every platform.
Report validateFight(const Fight& fight, const Rules& rules, const OrderedMap<Kit>& kits, const RunOptions& opts = {});

// Phase 2: the ledger from inputs alone. Claims are ignored and the clock runs.
inline Report simulateFight(const Fight& fight, const Rules& rules, const OrderedMap<Kit>& kits) {
  return validateFight(fight, rules, kits, RunOptions{false, true});
}

// ---------- Phase 3: a fight run one step at a time ----------

// A move the fighter can use right now: in their tier, requirements met, affordable, not disabled.
struct MoveOption {
  std::string input, kind;
  Int startup = 0;            // with every modifier (Burden, Spent, Indicted…)
  Int whiffRecovery = 0;      // the kit's own, else the clock default for its kind
  std::optional<Int> onBlock, onHit, damage;
  std::optional<std::string> hitState, counterHitState;
  bool airTargetOnly = false;
  Int reach = 0;               // centre-to-centre mm (1-D distance)
  bool hitsGrounded = false;   // reaches a downed fighter (oki)
  bool downedOnly = false;     // only against a downed fighter
  std::string breakInput;      // throws: the button that breaks it; empty if unbreakable
  std::vector<std::string> roles;  // the kit's own roles, else deriveRoles
  std::optional<std::pair<Int, Int>> armour, evasive;  // the kit's frames (Power Crush, evasion)
  bool tracks = false;         // a sidestep doesn't evade it
  // Parries (2026-12-21): see Move. catchWindow is resolved (kit, else rules.parry; 0 = no limit).
  std::optional<std::string> limb, height;
  Int catchWindow = 0;
  std::optional<Int> catchRange;
  std::vector<std::string> catchLimbs, catchHeights;
};

// A teleport the fighter can use right now (Fleet Revision). `startup` includes stage modifiers.
struct TeleportOption {
  std::string input;
  Int startup = 0;
  Move::Teleport tp;
  // The gap after it, from `gap`.
  Int gapAfter(Int gap, Int minGap) const { return tp.behindWithin ? (gap <= *tp.behindWithin ? minGap : std::max(minGap, gap - tp.distance)) : gap + tp.distance; }
};

// A move's roles when the kit gives none, from its data alone:
//   throw, parry                        — its kind
//   poke (startup ≤ 12) or heavy (≥ 16) — speed
//   launcher (launch, ground bounce), knockdown (hard/soft KD), setup (crumple, stagger, latch) — hit state
//   safe (≥ −2 on block), plus (> 0 on block), unsafe (≤ −10 on block)
//   long (reach ≥ 1.5 m), armour (armour frames: Power Crush), evasive (evasive frames)
std::vector<std::string> deriveRoles(const MoveOption& o);

// A move's reach (mm, centre to centre): its own, else the body's light (button 1), heavy or throw reach.
Int moveReach(const Move& m, const std::string& token, const MovementProfile& body);
// A kit's movement at a tier, with the tier rewrites of its lever ratings applied.
MovementProfile movementAtTier(const Kit& kit, const MovementBaseline& baseline, Int tier);

// Does a parry's `catches` filter cover a strike? Untagged strikes are caught, with `why` saying
// which tag is missing; a miss sets caught false and `why` to the reason.
struct ParryCatch {
  bool caught = true;
  std::string why;
};
ParryCatch parryCatches(const std::vector<std::string>& limbs, const std::vector<std::string>& heights, const std::optional<std::string>& limb,
                        const std::optional<std::string>& height);
ParryCatch parryCatches(const Move& parry, const Move& strike);

// What a player sees of a fighter: the HUD snapshot plus the body's visible situation.
struct FighterView {
  std::string id;
  Snapshot snap;
  bool airborne = false, bodiless = false, halted = false;  // halted: Collapse
  std::optional<std::string> vulnerable;  // vulnerable state, "downed" included
  std::optional<Int> window;              // frames left to act on it
  bool convertible = false;
  Int sidestepEvade = 0;                  // frames for a sidestep to leave a linear attack's path
  std::optional<Int> room;                // mm behind them to the arena edge (unset: no edge)
  Int seedsUnderfoot = 0;                 // floor seeds they're standing on
  std::optional<std::pair<std::string, Int>> stepOff;  // the quickest movement off them, and the frame it's clear
  Int seedFuse = 0;                       // a planter's own seeds: frames from set off to burst
  Int grabEscape = 0;                     // free frames they need to get out of a grab's way, or hit first
  bool pinned = false, canTurn = false;   // a body seed holds them down; the season can turn
  std::optional<std::string> quickRise;   // "quick-rise" if the last knockdown allows it
  Int forwardDash = 0, backDash = 0;      // mm a dash covers
};

class Session {
 public:
  // `fight.rounds` is ignored: rounds and steps are fed in. The default options run the AI's way:
  // claims off, clock on.
  Session(Fight fight, Rules rules, OrderedMap<Kit> kits, RunOptions opts = RunOptions{false, true});
  ~Session();
  Session(const Session&) = delete;
  Session& operator=(const Session&) = delete;

  void beginRound(const std::string& name);
  void beginRound(Round round);  // with its sets and round claims; its steps are ignored (feed them to step)
  const LedgerRow& step(Step step);  // the row it produced
  void endRound();
  Report finish();  // once, at the end

  FighterView view(const std::string& id);
  Int advOn(const std::string& id, const std::string& other);  // 0 when there's no advantage
  Int gap(const std::string& id, const std::string& other);    // 1-D distance, mm (0 when it's off)
  std::vector<MoveOption> options(const std::string& id);
  // Applies the time the last step took (Exhaustion rest, regen, state drains and expiry) now rather
  // than when the next step starts, so view() and options() show what the next step will start from.
  void settle();
  // The frame of a back dash by which the fighter has covered `mm` (past its end: frames + 1).
  Int backDashFrameToCover(const std::string& id, Int mm);
  // State moves that enter a stance the fighter isn't in (kind "state:<id>").
  std::vector<MoveOption> stances(const std::string& id);
  std::vector<TeleportOption> teleports(const std::string& id);
  Int frame() const;
  std::size_t errorCount() const;
  const Rules& rules() const;

 private:
  struct Impl;
  std::unique_ptr<Impl> impl_;
};

}  // namespace ub
