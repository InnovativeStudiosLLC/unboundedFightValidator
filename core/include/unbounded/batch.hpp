#pragma once
// Phase 4: batch balance runs.
//
// Plays one matchup over a range of seeds and adds the results up. Integers only, like the rest of
// the core: rates are counts, averages are sums, and the CLI does the division. Each seed's fight is
// independent, so a range can be split (across threads, say) and the parts merged back: merged in
// seed order, the result is identical to one run over the whole range, key order included.

#include <cstdint>
#include <string>
#include <vector>

#include "unbounded/ai.hpp"
#include "unbounded/types.hpp"

namespace ub {

struct BatchOptions {
  std::uint64_t firstSeed = 1;
  Int count = 100;         // seeds firstSeed .. firstSeed + count − 1
  Int roundFrames = 3600;  // time-out, as in PlayOptions
  Int maxSteps = 4000;
};

struct FighterTally {
  Int wins = 0;              // KOs plus time-out wins
  Int koWins = 0;
  Int timeoutWins = 0;
  Int healthLeftOnWin = 0;   // sum of the winner's health at the end (how close the wins were)
  Int damageDealt = 0;       // sum over fights of the opponent's starting minus ending health
  OrderedMap<Int> inputs;    // input → times used (every step this fighter acted in)
  OrderedMap<MoveDamage> damageBy;  // input → opponent health it took, and on how many steps
};

struct BatchResult {
  Int fights = 0;
  Int draws = 0, stalled = 0;
  Int framesSum = 0, framesMin = 0, framesMax = 0;
  Int stepsSum = 0;
  Int illegalFights = 0;                    // fights where the engine rejected an AI step (should be 0)
  std::vector<std::uint64_t> illegalSeeds;  // sorted; the first few are enough to replay
  OrderedMap<FighterTally> fighters;        // keyed by fighter id, in fight order
  OrderedMap<Int> provisional;              // provisional AI defaults hit, summed
};

// Plays opts.count seeds of the 1v1 `fight` with the ledger off.
BatchResult runBatch(const Fight& fight, const Rules& rules, const OrderedMap<Kit>& kits, const OrderedMap<Profile>& profiles,
                     const BatchOptions& opts);

// Adds `part` into `into` (for split ranges). Merge parts in seed order for identical output.
void merge(BatchResult& into, const BatchResult& part);

}  // namespace ub
