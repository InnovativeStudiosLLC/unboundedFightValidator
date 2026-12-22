#pragma once
// Match selection: scores how exciting an AI fight was to watch, so the best of a batch can be picked
// for playback. Reads the finished ledger only and changes nothing. Integers only.
// The weights are a first guess, to be tuned against which fights actually get picked by eye.

#include "unbounded/ai.hpp"

namespace ub {

// Weights of each part (every part is scored 0–100). The first five add, the last two subtract.
struct HighlightWeights {
  Int comeback = 30, closeFinish = 20, leadChanges = 15, moments = 25, variety = 10;
  Int downtime = 15, length = 10;
};

struct Highlight {
  Int score = 0;
  // The parts, 0–100.
  Int comeback = 0, closeFinish = 0, leadChanges = 0, moments = 0, variety = 0, downtime = 0, length = 0;
  // The raw facts behind them.
  Int deficit = 0;       // largest health (%) the winner trailed by
  Int leads = 0;         // times the health lead changed hands
  Int winnerHealth = 0;  // % left at the end (0 if there's no winner)
  Int quietFrames = 0;   // longest stretch with nobody losing health
  OrderedMap<Int> events;  // "guard break", "crater", … → times seen
};

// `r` must come from a play() with the ledger on.
Highlight scoreHighlight(const PlayResult& r, const HighlightWeights& w = {});

}  // namespace ub
