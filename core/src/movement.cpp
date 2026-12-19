#include "unbounded/movement.hpp"

#include <algorithm>

namespace ub {
namespace {

// Fixed mm → whole mm, rounding half up.
Int toMm(Int raw) { return roundHalfUp(raw, Fixed::kScale); }

// Ramp shape of frame t (1-based) in a T-frame burst whose ramp lasts R frames (R may be fractional):
// up for R frames, hold, down for R. Weights are Fixed so a 3.6-frame ramp is exact.
Int weight(Int t, Int frames, Int rampRaw) { return std::min({t * Fixed::kScale, rampRaw, (frames + 1 - t) * Fixed::kScale}); }

BurstMove makeBurst(Int distance, Fixed peak, Fixed ramp, Int clearance) {
  BurstMove m;
  m.distance = distance;
  m.peak = Fixed{std::max<Int>(peak.raw, 1)};
  const Int rampRaw = std::max<Int>(ramp.raw, 1);
  const Int target = distance * Fixed::kScale;
  // Shortest duration T whose ramp-up / hold / ramp-down profile covers the distance.
  // Speed in frame t = peak × weight(t) / ramp, so covered(T) = peak × Σ weights / ramp.
  Int frames = 1;
  auto covered = [&](Int T) {
    Int w = 0;
    for (Int t = 1; t <= T; ++t) w += weight(t, T, rampRaw);
    return m.peak.raw * w / rampRaw;
  };
  while (covered(frames) < target && frames < 1000) ++frames;
  m.frames = frames;
  Int sum = 0;
  for (Int t = 1; t <= frames; ++t) {
    sum = std::min(target, sum + m.peak.raw * weight(t, frames, rampRaw) / rampRaw);
    if (t == frames) sum = target;
    m.travelled.push_back(toMm(sum));
    if (!m.clearFrame && toMm(sum) >= clearance) m.clearFrame = t;
  }
  return m;
}

Int scaled(Int base, Int pct) { return roundHalfUp(base * pct, 100); }
Fixed scaled(Fixed base, Int pct) { return Fixed{roundHalfUp(base.raw * pct, 100)}; }
Int slower(Int frames, Int pct) { return std::max<Int>(1, roundHalfUp(frames * 100, std::max<Int>(pct, 1))); }
Fixed slower(Fixed frames, Int pct) { return Fixed{std::max<Int>(Fixed::kScale / 10, roundHalfUp(frames.raw * 100, std::max<Int>(pct, 1)))}; }

// Frames to cover `target` (Fixed mm) from speed v0, accelerating at `a` up to `top`.
Int rampFrames(Int target, Int v0, Int a, Int top) {
  if (target <= 0) return 0;
  Int pos = 0, v = v0, f = 0;
  while (pos < target) {
    v = std::min(top, v + a);
    if (v <= 0) return 1 << 30;  // can't move
    pos += v;
    ++f;
  }
  return f;
}

}  // namespace

Int BurstMove::frameToCover(Int mm) const {
  for (std::size_t i = 0; i < travelled.size(); ++i)
    if (travelled[i] >= mm) return static_cast<Int>(i) + 1;
  return frames + 1;
}

Int ratingPercent(const MovementBaseline& b, Int rating) { return b.ratingBase + b.ratingPerPoint * rating; }

const std::vector<std::string>& movementOverrideKeys() {
  static const std::vector<std::string> keys = {
      "walkForward", "walkBack", "run", "airDrift", "burstFrames", "accelerationFrames",
      "sidestepDistance", "sidestepSpeed", "forwardDashDistance", "forwardDashSpeed", "backDashDistance", "backDashSpeed",
      "lightExtension", "heavyExtension", "throwExtension", "pushback",
  };
  return keys;
}

MovementProfile deriveMovement(const MovementBaseline& b, const MovementRatings& r) {
  auto pct = [&](const char* lever) { return ratingPercent(b, r.rating(lever)); };
  // An override replaces the rating-derived value outright.
  auto fixedOr = [&](const char* key, Fixed v) { const Fixed* o = r.overrides.find(key); return o ? *o : v; };
  auto intOr = [&](const char* key, Int v) { const Fixed* o = r.overrides.find(key); return o ? roundHalfUp(o->raw, Fixed::kScale) : v; };

  MovementProfile p;
  p.walkForward = fixedOr("walkForward", scaled(b.walkForward, pct("walk")));
  p.walkBack = fixedOr("walkBack", scaled(b.walkBack, pct("walk")));
  p.run = fixedOr("run", scaled(b.run, pct("run")));
  p.hasAir = r.rating("air") > 0;
  p.airDrift = p.hasAir ? fixedOr("airDrift", scaled(b.airDrift, pct("air"))) : Fixed{};
  p.burstFrames = fixedOr("burstFrames", slower(b.burstFrames, pct("burst")));
  p.accelerationFrames = intOr("accelerationFrames", slower(b.accelerationFrames, pct("acceleration")));
  p.acceleration = Fixed{roundHalfUp(std::max(p.run.raw, p.walkForward.raw) * 2, p.accelerationFrames * 2)};

  // Rating r: distance × m and peak speed × m², so a better move goes further and arrives sooner.
  auto speed = [&](Fixed base, const char* lever) { return scaled(scaled(base, pct(lever)), pct(lever)); };
  const Int ssD = intOr("sidestepDistance", scaled(b.sidestepDistance, pct("sidestep")));
  const Fixed ssV = fixedOr("sidestepSpeed", speed(b.sidestepSpeed, "sidestep"));
  const Int fdD = intOr("forwardDashDistance", scaled(b.forwardDashDistance, pct("forwardDash")));
  const Fixed fdV = fixedOr("forwardDashSpeed", speed(b.forwardDashSpeed, "forwardDash"));
  const Int bdD = intOr("backDashDistance", scaled(b.backDashDistance, pct("backDash")));
  const Fixed bdV = fixedOr("backDashSpeed", speed(b.backDashSpeed, "backDash"));
  p.sidestep = makeBurst(ssD, ssV, p.burstFrames, b.clearance);
  p.forwardDash = makeBurst(fdD, fdV, p.burstFrames, b.clearance);
  p.backDash = makeBurst(bdD, bdV, p.burstFrames, b.clearance);
  // Spent: a tired body is slower, not just shorter — less distance, same time.
  p.spentForwardDash = makeBurst(scaled(fdD, b.spentDashPercent), scaled(fdV, b.spentDashPercent), p.burstFrames, b.clearance);

  const Int range = pct("range");
  p.lightExtension = intOr("lightExtension", scaled(b.lightExtension, range));
  p.heavyExtension = intOr("heavyExtension", scaled(b.heavyExtension, range));
  p.throwExtension = intOr("throwExtension", scaled(b.throwExtension, range));
  p.lightReach = 2 * b.bodyRadius + p.lightExtension;
  p.heavyReach = 2 * b.bodyRadius + p.heavyExtension;
  p.throwReach = 2 * b.bodyRadius + p.throwExtension;
  p.pushback = intOr("pushback", scaled(b.pushback, pct("pushback")));
  p.dashCancelFrame = std::max<Int>(1, roundHalfUp(p.forwardDash.frames * b.dashCancelPercent, 100));
  p.crossFrames = framesToCover(p, b.arenaCross, false);
  return p;
}

Int framesToCover(const MovementProfile& p, Int mm, bool spent) {
  if (mm <= 0) return 0;
  const Int target = mm * Fixed::kScale;
  // Walk from a standstill, ramping at the sustained acceleration.
  Int best = rampFrames(target, 0, p.acceleration.raw, p.walkForward.raw);
  // Dash, then run out of it (from walk speed, ramping up to run speed) if the dash falls short.
  const BurstMove& dash = spent ? p.spentForwardDash : p.forwardDash;
  if (dash.travelled.back() >= mm) best = std::min(best, std::max(dash.frameToCover(mm), std::min(p.dashCancelFrame, dash.frames)));
  else {
    const Int rest = target - dash.travelled.back() * Fixed::kScale;
    best = std::min(best, dash.frames + rampFrames(rest, p.walkForward.raw, p.acceleration.raw, std::max(p.run.raw, p.walkForward.raw)));
  }
  return best;
}

}  // namespace ub
