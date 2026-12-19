#pragma once
#include "unbounded/types.hpp"

namespace ub {

// Checks a choreographed fight against the fighters' kits and the universal rules.
// Pure: no I/O, no globals, no floating point. `kits` is keyed by fighter-entry id.
// Same inputs give the same report on every platform.
Report validateFight(const Fight& fight, const Rules& rules, const OrderedMap<Kit>& kits);

}  // namespace ub
