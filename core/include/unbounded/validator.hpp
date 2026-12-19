#pragma once
#include "unbounded/types.hpp"

namespace ub {

struct RunOptions {
  bool checkClaims = true;  // false: claims, `at`, `adv` and startup values are ignored (run forward)
  bool clock = false;       // advance a frame clock beat by beat and apply the time-based rules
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

}  // namespace ub
