#include "unbounded/space.hpp"

#include <algorithm>
#include <limits>

namespace ub {

Cell* Map::cellAt(Int col, Int row) {
  if (col < 0 || row < 0 || col >= cols || row >= rows) return nullptr;
  return &cells[static_cast<std::size_t>(row * cols + col)];
}
const Cell* Map::cellAt(Int col, Int row) const { return const_cast<Map*>(this)->cellAt(col, row); }

std::optional<std::pair<Int, Int>> Map::cellOf(Point p) const {
  const Int col = floorDiv(p.x - origin.x, cellSize), row = floorDiv(p.y - origin.y, cellSize);
  if (!cellAt(col, row)) return std::nullopt;
  return std::make_pair(col, row);
}

Int Map::threshold(const Cell& c) const {
  if (c.layer <= 1) {
    const Int* t = materials.find(c.material);
    return t ? *t : 3;
  }
  const std::size_t i = static_cast<std::size_t>(c.layer - 2);
  return i < strata.size() ? strata[i] : (strata.empty() ? 3 : strata.back());
}

Int Map::craterRadiusFor(Int t) const {
  Int r = 0;
  for (const auto& [upTo, radius] : craterRadius) {
    r = radius;
    if (t <= upTo) return radius;
  }
  return r;
}

namespace {

void openCrater(Map& m, Int col, Int row, Int radius, Int carry, CrackResult& out) {
  out.crateredAt.emplace_back(col, row);
  for (Int r = row - radius; r <= row + radius; ++r)
    for (Int c = col - radius; c <= col + radius; ++c) {
      Cell* cell = m.cellAt(c, r);
      if (!cell) continue;
      cell->layer += 1;
      cell->cracks = 0;
      cell->crater = true;
    }
  // Lip walls on every edge between this crater and ground outside it. Edges are cell borders, so they
  // stay exact integers.
  const Int s = m.cellSize;
  for (Int r = row - radius; r <= row + radius; ++r)
    for (Int c = col - radius; c <= col + radius; ++c) {
      if (!m.cellAt(c, r)) continue;
      const Int x0 = m.origin.x + c * s, y0 = m.origin.y + r * s;
      struct Edge { Int dc, dr; Point a, b; };
      const Edge edges[] = {{-1, 0, {x0, y0}, {x0, y0 + s}}, {1, 0, {x0 + s, y0}, {x0 + s, y0 + s}},
                            {0, -1, {x0, y0}, {x0 + s, y0}}, {0, 1, {x0, y0 + s}, {x0 + s, y0 + s}}};
      for (const auto& e : edges) {
        const Int nc = c + e.dc, nr = r + e.dr;
        const bool insideCrater = nc >= col - radius && nc <= col + radius && nr >= row - radius && nr <= row + radius;
        if (insideCrater) continue;
        m.walls.push_back(Segment{e.a, e.b, "lip " + std::to_string(c) + "," + std::to_string(r)});
        ++out.lipWallsAdded;
      }
    }
  // Cracks beyond the threshold carry into the layer below the impact cell.
  if (carry > 0) {
    Cell* centre = m.cellAt(col, row);
    centre->cracks = carry;
    const Int t = m.threshold(*centre);
    if (centre->cracks >= t) openCrater(m, col, row, m.craterRadiusFor(t), centre->cracks - t, out);
  }
}

}  // namespace

CrackResult crackAt(Map& m, Point p, const CrackProfile& profile) {
  CrackResult out;
  const auto cell = m.cellOf(p);
  if (!cell) return out;
  const auto [col, row] = *cell;
  // Crack every cell in the footprint first, then open craters, so one slam's footprint is judged
  // against the floor as it was when the slam landed.
  std::vector<std::pair<Int, Int>> breaking;
  for (Int r = row - profile.radius; r <= row + profile.radius; ++r)
    for (Int c = col - profile.radius; c <= col + profile.radius; ++c) {
      Cell* x = m.cellAt(c, r);
      if (!x) continue;
      x->cracks += profile.cracks;
      out.cracked.emplace_back(c, r);
      if (x->cracks >= m.threshold(*x)) breaking.emplace_back(c, r);
    }
  // The impact cell breaks first if it's breaking; any other cell breaks only if a crater hasn't
  // already taken it down a layer.
  std::stable_sort(breaking.begin(), breaking.end(), [&](const auto& a, const auto& b) {
    return (a == std::make_pair(col, row)) > (b == std::make_pair(col, row));
  });
  for (const auto& [c, r] : breaking) {
    Cell* x = m.cellAt(c, r);
    const Int t = m.threshold(*x);
    if (x->cracks < t) continue;  // already dropped by an earlier crater this slam
    openCrater(m, c, r, m.craterRadiusFor(t), x->cracks - t, out);
  }
  return out;
}

Int isqrt(Int n) {
  if (n <= 0) return 0;
  Int x = n, y = (x + 1) / 2;
  while (y < x) { x = y; y = (x + n / x) / 2; }
  return x;
}

Int distance(Point a, Point b) {
  const Int dx = a.x - b.x, dy = a.y - b.y;
  return isqrt(dx * dx + dy * dy);
}

Int distanceToSegment(Point p, const Segment& s) {
  const Int vx = s.b.x - s.a.x, vy = s.b.y - s.a.y;
  const Int wx = p.x - s.a.x, wy = p.y - s.a.y;
  const Int len2 = vx * vx + vy * vy;
  const Int dot = vx * wx + vy * wy;
  if (len2 == 0 || dot <= 0) return distance(p, s.a);
  if (dot >= len2) return distance(p, s.b);
  // Perpendicular distance = |cross| / |v| = floor(sqrt(cross² / len2)), exactly.
  // cross² fits in 64 bits while |cross| < 3×10⁹, i.e. for maps up to kMaxMapSpan (38 m) across.
  const Int cross = vx * wy - vy * wx;
  return isqrt((cross * cross) / len2);
}

bool inside(const Map& m, Point p) {
  if (m.edgeCircle) {
    const Int dx = p.x - m.edgeCircle->c.x, dy = p.y - m.edgeCircle->c.y;
    return dx * dx + dy * dy <= m.edgeCircle->r * m.edgeCircle->r;
  }
  // Ray casting with integer cross products.
  bool in = false;
  const auto& poly = m.edgePolygon;
  for (std::size_t i = 0, j = poly.size() - 1; i < poly.size(); j = i++) {
    const Point a = poly[i], b = poly[j];
    if ((a.y > p.y) != (b.y > p.y)) {
      // p.x < a.x + (p.y - a.y) * (b.x - a.x) / (b.y - a.y), rearranged to avoid division
      const Int lhs = (p.x - a.x) * (b.y - a.y), rhs = (p.y - a.y) * (b.x - a.x);
      if ((b.y - a.y) > 0 ? lhs < rhs : lhs > rhs) in = !in;
    }
  }
  return in;
}

Int nearestWall(const Map& m, Point p) {
  Int best = std::numeric_limits<Int>::max();
  if (m.edgeCircle) best = std::max<Int>(0, m.edgeCircle->r - distance(p, m.edgeCircle->c));
  for (std::size_t i = 0; i < m.edgePolygon.size(); ++i)
    best = std::min(best, distanceToSegment(p, Segment{m.edgePolygon[i], m.edgePolygon[(i + 1) % m.edgePolygon.size()], ""}));
  for (const auto& w : m.walls) best = std::min(best, distanceToSegment(p, w));
  for (const auto& c : m.columns) best = std::min(best, std::max<Int>(0, distance(p, c.c) - c.r));
  return best;
}

}  // namespace ub
