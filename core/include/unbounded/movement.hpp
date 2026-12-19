#pragma once
// Movement: universal baselines, scaled per character by lever ratings, then optionally overridden.
// Everything is integer. Distances are millimetres; speeds and accelerations are Fixed mm per frame
// (and per frame²) so a 1.5 mm/f² ramp is exact.
//
// Two accelerations, deliberately separate, both written as frames to full speed:
// - burst: frames from a standstill to the peak speed of a sidestep or dash. It decides the frame a
//   sidestep is out of an attack's path (the Lili sidestep).
// - acceleration: frames from a standstill to running speed (walk speed-up, dash into run). It decides
//   how long it takes to cross a large arena.

#include <optional>
#include <string>
#include <vector>

#include "unbounded/fixed.hpp"
#include "unbounded/ordered.hpp"

namespace ub {

// Universal numbers at rating 5. All provisional until Jacob tunes them in Notion.
struct MovementBaseline {
  Int mmPerWidth = 800;        // 1 width = one body width
  Int bodyRadius = 400;        // bodies touch at 2 × radius
  Int clearance = 400;         // lateral distance that takes a body out of a linear attack's path
  Int ratingBase = 50;         // multiplier % = base + perPoint × rating
  Int ratingPerPoint = 10;
  Fixed walkForward = Fixed::fromInt(30), walkBack = Fixed::fromInt(20), run = Fixed::fromInt(100), airDrift = Fixed::fromInt(20);
  // Burst moves: distance and peak speed (mm/f). Duration follows from the burst ramp.
  // Baselines are set so rating 5 lands on 16f / 16f / 20f.
  Int sidestepDistance = 600, forwardDashDistance = 1600, backDashDistance = 1200;
  Fixed sidestepSpeed = Fixed::fromInt(47), forwardDashSpeed = Fixed::fromInt(125), backDashSpeed = Fixed::fromInt(72);
  Fixed burstFrames = Fixed::fromInt(4);  // frames to the peak speed of a sidestep or dash (fractional)
  Int accelerationFrames = 30;  // frames from a standstill to running speed
  Int lightExtension = 400, heavyExtension = 600, throwExtension = 200, pushback = 400;
  Int spentDashPercent = 75;
  Int dashCancelPercent = 100;            // how far through a forward dash (% of its frames) an attack can come out
  Int arenaCross = 20000;                 // distance used for the "cross the arena" stat
};

// Notion's lever points. Missing = 5 (baseline). `air: 0` means no air mobility at all.
struct MovementRatings {
  OrderedMap<Int> values;                 // walk, forwardDash, backDash, sidestep, run, air, burst, acceleration, range, pushback
  std::vector<std::string> provisional;   // which ratings are guesses, not Notion values
  OrderedMap<Fixed> overrides;            // absolute per-character tuning, keyed by profile field (see movement.cpp)
  Int rating(std::string_view lever) const { const Int* v = values.find(lever); return v ? *v : 5; }
};

// A discrete burst move (sidestep, dash): speed ramps up to its peak over the burst frames, holds, and
// ramps down the same way. A quicker ramp gets the body moving sooner, so the move clears sooner and
// ends sooner.
struct BurstMove {
  Int distance = 0;        // mm
  Int frames = 0;          // total frames (derived)
  Fixed peak;              // top speed reached, mm/f
  std::vector<Int> travelled;  // mm covered by the end of frame 1..frames
  std::optional<Int> clearFrame;  // first frame the body is `clearance` mm out of the way (sidesteps)
  Int frameToCover(Int mm) const;  // first frame with travelled ≥ mm; past the end → frames + 1
};

struct MovementProfile {
  Fixed walkForward, walkBack, run, airDrift;
  bool hasAir = true;
  Fixed burstFrames;
  Int accelerationFrames = 0;
  Fixed acceleration;  // mm/f², derived: run speed ÷ acceleration frames
  BurstMove sidestep, forwardDash, backDash, spentForwardDash;
  Int lightReach = 0, heavyReach = 0, throwReach = 0;  // centre-to-centre mm
  Int lightExtension = 0, heavyExtension = 0, throwExtension = 0;
  Int pushback = 0;
  Int dashCancelFrame = 0;  // first frame of a forward dash an attack can start after
  Int crossFrames = 0;  // frames to cover baseline.arenaCross from a standstill (dash into run)
};

Int ratingPercent(const MovementBaseline& b, Int rating);
MovementProfile deriveMovement(const MovementBaseline& b, const MovementRatings& r);

// Fastest way to cover `mm` from a standstill: walk, or dash (into a run if the dash isn't enough).
// Returns frames until the distance is covered and an attack can start (a dash can only be
// cancelled into an attack from its cancel frame). `spent` uses the Spent (shorter) dash.
Int framesToCover(const MovementProfile& p, Int mm, bool spent);

// The profile field names `overrides` may set, for load-time validation.
const std::vector<std::string>& movementOverrideKeys();

}  // namespace ub
