#pragma once
// Phase 3: fighters pick their own moves.
//
// A rule-based policy, not ML. Each fighter has a small preference profile (data). Every exchange,
// both fighters choose at once from what they can see (the HUD state, their own kit), and frames
// decide what happens. Each exchange is written as ordinary fight steps and fed to the same engine
// that checks choreographed fights, so an AI fight is legal by construction, and `play` reports it
// if it isn't.
//
// Deterministic: one core-owned RNG (PCG32), seeded per fight. Integers only.

#include <cstdint>
#include <string>
#include <vector>

#include "unbounded/types.hpp"
#include "unbounded/validator.hpp"

namespace ub {

// PCG32 (O'Neill, pcg-random.org). Platform-independent: unsigned 64/32-bit arithmetic only.
class Rng {
 public:
  explicit Rng(std::uint64_t seed, std::uint64_t stream = 54);
  std::uint32_t next();
  // Uniform in [0, n). Rejection sampling, so there's no modulo bias and no std:: distribution.
  Int below(Int n);
  // Index into `weights` chosen in proportion to them; -1 if they're all zero.
  Int weighted(const std::vector<Int>& weights);

 private:
  std::uint64_t state_ = 0, inc_ = 0;
};

// A character's or style's preferences. Weights are relative integers; a missing key is 0.
struct Profile {
  std::string id;
  std::string style;
  // Intents by situation: attack, throw, block, sidestep, parry, walk, backdash, stance (enter a
  // stance such as Hold). `inStance` replaces them while the fighter holds a guarding stance.
  OrderedMap<Int> neutral, plus, minus, inStance;
  // Spacing (2026-12-28, optional). In neutral, `outranged` replaces the table while they can hit me
  // and I can't hit them, and `outranging` while it's the other way round. Range = the longest strike
  // each would use. Unset: distance only decides which moves reach.
  OrderedMap<Int> outranged, outranging;
  // % of strikes this fighter reacts to while not attacking: a sidestep if there's time for reaction +
  // the sidestep to clear, else a block if there's time to react. Also closes the gap on a whiff that's
  // too far away to punish. 0 = off.
  Int reactRate = 0;
  OrderedMap<Int> moves;      // input → weight when picking an attack, throw or parry
  // Archetype profiles: role → weight, for any kit. A move the `moves` map doesn't name weighs the
  // sum of its roles' weights (see deriveRoles).
  OrderedMap<Int> roles;
  Int punishRate = 100;       // % of guaranteed punishes taken
  Int perfectGuardRate = 0;   // % of blocks that are Perfect Guards
  // Only with rules.presses: % of strikes met with a frame-perfect press, and % of staggers mashed
  // when they don't go for the timed block (provisional).
  Int timedPressRate = 10, mashRate = 100;
  // How they mash: frames between presses (2 is an expert drumming every other frame), and % of the
  // time they're still pressing when they recover.
  Int mashGap = 4, overpressRate = 25;
  Int quickRiseRate = 100;    // % of quick-rises when the knockdown allows one
  // Oki (Tekken): the downed fighter's wake-up (stayDown, backRoll, sideRoll, rise, quickRise) and
  // the attacker's pressure (groundHit, meaty, throw, wait).
  OrderedMap<Int> oki, okiAttack;
  // Throw breaks: % of throws they try to break, % they press the right button for (else a guess),
  // and when they react (frame reactionFrames + 0..reactionSpread−1 after the throw connects).
  Int breakRate = 0, breakRead = 34, reactionFrames = 12, reactionSpread = 6;
  // Reads (Phase 4): how far, 0–100, the intent mix moves toward the counter to what the opponent
  // has been choosing in that situation. It ramps in over the first `readAfter` choices seen.
  // The profile's table still sets the repertoire: an intent weighted 0 there stays 0.
  Int adapt = 50, readAfter = 20;  // provisional
};

struct PlayOptions {
  std::uint64_t seed = 1;
  Int roundFrames = 3600;  // time-out
  Int maxSteps = 4000;     // a guard against a fight that never ends
  bool ledger = true;      // false: the report keeps only the last row (Phase 4: batch runs don't need it)
};

// What one fighter's input did to the opponent's health (Phase 4): damage in health points, and
// hits = the steps it took health on. Throws, wall and floor damage on the step count to its input.
struct MoveDamage {
  Int damage = 0;
  Int hits = 0;
};

struct PlayResult {
  Report report;              // the engine's ledger of the AI's fight
  std::vector<Step> steps;    // the inputs the AI produced: replayable with fight-validate
  std::string winner;         // fighter id, or "" for a draw
  std::string how;            // "KO", "time-out", "draw", "stalled"
  Int frames = 0;
  Int illegal = 0;            // engine errors raised by the AI's own steps (should be 0)
  OrderedMap<Int> provisional;  // provisional AI defaults that were hit, with counts
  // fighter id → input → the opponent health it took. Health lost on the loser's own step (if
  // any) counts to the opponent under "(own step)", so the inputs add up to the damage dealt.
  OrderedMap<OrderedMap<MoveDamage>> damage;
};

// Plays one round of a 1v1 fight to a result. `fight.fighters` must hold exactly two fighters;
// `fight.rounds` is ignored. `profiles` is keyed by fighter id.
PlayResult play(const Fight& fight, const Rules& rules, const OrderedMap<Kit>& kits, const OrderedMap<Profile>& profiles,
                const PlayOptions& opts = {});

}  // namespace ub
