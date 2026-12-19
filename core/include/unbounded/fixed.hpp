#pragma once
// Fixed-point numbers for the few fractional values in kits and rules (2.25× conversion, +8% layer
// damage, 1.5 widths of carry). The simulation never uses float or double: floating-point results can
// differ between CPUs and compilers, which would break cross-platform determinism and rollback.

#include <cstdint>
#include <string>

namespace ub {

using Int = std::int64_t;

struct Fixed {
  static constexpr Int kScale = 10000;  // four decimal places
  Int raw = 0;

  static constexpr Fixed fromInt(Int v) { return Fixed{v * kScale}; }
  friend constexpr bool operator==(Fixed a, Fixed b) { return a.raw == b.raw; }
};

// floor(num / den) for den > 0. C++ integer division truncates toward zero, so negatives need a fix-up.
constexpr Int floorDiv(Int num, Int den) {
  Int q = num / den;
  if ((num % den != 0) && (num < 0)) --q;
  return q;
}

// JS Math.round(num / den): round half toward +infinity. den must be positive and even.
constexpr Int roundHalfUp(Int num, Int den) { return floorDiv(num + den / 2, den); }

// The way JS prints the same number: 2.25 → "2.25", 2 → "2", 0.08 → "0.08", -1.5 → "-1.5".
inline std::string formatFixed(Fixed f) {
  Int v = f.raw;
  std::string sign;
  if (v < 0) { sign = "-"; v = -v; }
  std::string out = sign + std::to_string(v / Fixed::kScale);
  Int frac = v % Fixed::kScale;
  if (frac == 0) return out;
  std::string digits = std::to_string(frac);
  digits.insert(0, 4 - digits.size(), '0');
  while (!digits.empty() && digits.back() == '0') digits.pop_back();
  return out + "." + digits;
}

}  // namespace ub
