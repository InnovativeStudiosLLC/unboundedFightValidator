#pragma once
// The arena as space: a flat top-down plane in integer millimetres.
// A map is an edge (circle or polygon), wall segments, round obstacles (columns) and a grid of floor
// cells. Every cell has its own material, layer and crack count, so slams crack an area of the stage,
// not the whole stage. Crater edges become lip walls. All integer: no trigonometry, no floats.

#include <optional>
#include <string>
#include <vector>

#include "unbounded/fixed.hpp"
#include "unbounded/ordered.hpp"

namespace ub {

// Largest map span (mm) the exact integer geometry supports (cross products of two diagonals must
// square inside 64 bits); the loader rejects bigger maps. 38 m covers the 23 m Greek Arena with room.
inline constexpr Int kMaxMapSpan = 38000;

struct Point { Int x = 0, y = 0; };
struct Segment { Point a, b; std::string id; };
struct Circle { Point c; Int r = 0; std::string id; };

struct Cell {
  std::string material;   // sets the layer-1 crack threshold
  Int layer = 1;
  Int cracks = 0;
  bool crater = false;
};

// How hard a slam hits the floor: cracks added to each cell within `radius` cells of the impact.
struct CrackProfile { Int cracks = 1; Int radius = 0; };

struct Map {
  std::string name;
  std::optional<Circle> edgeCircle;      // the arena boundary: a circle…
  std::vector<Point> edgePolygon;        // …or a polygon (counter-clockwise)
  std::vector<Segment> walls;
  std::vector<Circle> columns;
  OrderedMap<Int> materials;             // material → cracks to break layer 1
  std::vector<Int> strata;               // cracks to break layer 2, 3, …  (Fibonacci by default)
  std::vector<std::pair<Int, Int>> craterRadius;  // (threshold ≤ N → radius in cells), ascending
  Int cellSize = 2000;
  Point origin;                          // the corner of cell (0, 0)
  Int cols = 0, rows = 0;
  std::vector<Cell> cells;               // row-major
  OrderedMap<Point> starts;
  OrderedMap<std::pair<Int, Int>> sections;  // fight-ledger section name → its centre cell

  Cell* cellAt(Int col, Int row);
  const Cell* cellAt(Int col, Int row) const;
  std::optional<std::pair<Int, Int>> cellOf(Point p) const;
  Int threshold(const Cell& c) const;    // cracks to break the cell's current layer
  Int craterRadiusFor(Int threshold) const;
};

struct CrackResult {
  std::vector<std::pair<Int, Int>> cracked;      // every cell that took cracks
  std::vector<std::pair<Int, Int>> crateredAt;   // centre cell of each crater that opened
  Int lipWallsAdded = 0;
};

// A slam lands at `p`. Each cell within profile.radius (square around the impact cell) takes
// profile.cracks. A cell that reaches its threshold opens a crater sized by that threshold: the crater's
// cells drop a layer with cracks reset, and any cracks past the threshold carry into the new layer
// (a big enough slam punches through more than one layer). New crater edges become lip walls.
CrackResult crackAt(Map& m, Point p, const CrackProfile& profile);

// Geometry (exact integer maths).
Int isqrt(Int n);                                  // floor(sqrt(n)) for n ≥ 0
Int distance(Point a, Point b);                    // floor of the Euclidean distance, mm
Int distanceToSegment(Point p, const Segment& s);  // floor, mm
bool inside(const Map& m, Point p);
// Distance from p to the nearest wall: the arena edge, wall segments (lips included) and columns.
Int nearestWall(const Map& m, Point p);

}  // namespace ub
