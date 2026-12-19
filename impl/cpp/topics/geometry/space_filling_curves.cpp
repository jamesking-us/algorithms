// Space-filling curves on a 2^k by 2^k grid. The Z-order (Morton) curve numbers a cell by interleaving the bits
// of x and y; the Hilbert curve does the same with a rotation of the quadrant at every level, so that consecutive
// cells always touch. A rectangle of cells becomes a set of index ranges along the curve: fewer ranges, fewer
// separate reads from a sorted index.
#include <algorithm>
#include <cstdlib>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

enum Column { X_BIT, Y_BIT, Z_DIGIT, H_X, H_Y, H_DIGIT };  // columns of the encoding table

using Cell = std::pair<int, int>;

// Interleave the bits: x's bits go to the even positions, y's to the odd ones.
int z_index(int x, int y, int order) {
  int z = 0;
  for (int b = 0; b < order; b++) {
    z |= ((x >> b) & 1) << (2 * b);
    z |= ((y >> b) & 1) << (2 * b + 1);
  }
  return z;
}

// The cell with Z index z: de-interleave the bits.
Cell z_cell(int z, int order) {
  int x = 0;
  int y = 0;
  for (int b = 0; b < order; b++) {
    x |= ((z >> (2 * b)) & 1) << b;
    y |= ((z >> (2 * b + 1)) & 1) << b;
  }
  return {x, y};
}

// Turn a quadrant of side s so that the curve inside it starts and ends where the order above needs it.
void rotate(int s, int& x, int& y, int rx, int ry) {
  if (ry == 0) {
    if (rx == 1) {
      x = s - 1 - x;
      y = s - 1 - y;
    }
    std::swap(x, y);
  }
}

// Pick the quadrant from the top bits, add the cells of the quadrants before it, rotate, and repeat.
// With a table, each level's bits and digit are shown in its row.
int hilbert_index(int x, int y, int order, TracedGrid* table) {
  const int n = 1 << order;
  int d = 0;
  int level = 0;
  for (int s = n / 2; s > 0; s /= 2) {
    const int rx = (x & s) != 0 ? 1 : 0;
    const int ry = (y & s) != 0 ? 1 : 0;
    const int digit = (3 * rx) ^ ry;  // which quarter of the curve, 0 to 3, the cell is in at this level
    if (table != nullptr) {
      table->set(level, H_X, rx);
      table->set(level, H_Y, ry);
      table->set(level, H_DIGIT, digit);
    }
    d += s * s * digit;
    rotate(n, x, y, rx, ry);
    level++;
  }
  return d;
}

// The cell with Hilbert index d, built up from the lowest level.
Cell hilbert_cell(int d, int order) {
  const int n = 1 << order;
  int x = 0;
  int y = 0;
  int t = d;
  for (int s = 1; s < n; s *= 2) {
    const int rx = 1 & (t / 2);
    const int ry = 1 & (t ^ rx);
    rotate(s, x, y, rx, ry);
    x += s * rx;
    y += s * ry;
    t /= 4;
  }
  return {x, y};
}

Cell cell_at(int d, int order, bool hilbert) { return hilbert ? hilbert_cell(d, order) : z_cell(d, order); }

std::vector<std::pair<double, double>> positions(const std::vector<Cell>& cells) {
  std::vector<std::pair<double, double>> out;
  for (const auto& [x, y] : cells) out.emplace_back(x, y);
  return out;
}

// Draw the curve four cells at a time. Returns how many of its steps jump to a cell that does not touch.
int draw(TracedPlane& plane, int order, bool hilbert) {
  const int n = 1 << order;
  std::vector<Cell> cells;
  int jumps = 0;
  for (int d = 0; d < n * n; d++) {
    const Cell cell = cell_at(d, order, hilbert);
    if (!cells.empty() && std::abs(cell.first - cells.back().first) + std::abs(cell.second - cells.back().second) > 1) {
      jumps++;
    }
    cells.push_back(cell);
    if (d % 4 == 3 || d == n * n - 1) plane.path("curve", positions(cells), false, "visited");
  }
  return jumps;
}

// Sorted indexes grouped into runs of consecutive numbers.
std::vector<std::pair<int, int>> ranges(const std::vector<int>& indexes) {
  std::vector<std::pair<int, int>> runs;
  for (int d : indexes) {
    if (!runs.empty() && runs.back().second == d - 1) {
      runs.back().second = d;
    } else {
      runs.emplace_back(d, d);
    }
  }
  return runs;
}

// Turn the rectangle of cells into ranges along the curve, and draw each range. Returns the number of ranges.
int query(TracedPlane& plane, const std::vector<int>& box, int order, bool hilbert, Tracer& t) {
  const int x1 = box[0], y1 = box[1], x2 = box[2], y2 = box[3];
  plane.path("query", {{x1 - 0.5, y1 - 0.5}, {x2 + 0.5, y1 - 0.5}, {x2 + 0.5, y2 + 0.5}, {x1 - 0.5, y2 + 0.5}}, true,
             "frontier");
  std::vector<int> indexes;
  for (int y = y1; y <= y2; y++) {
    for (int x = x1; x <= x2; x++) indexes.push_back(hilbert ? hilbert_index(x, y, order, nullptr) : z_index(x, y, order));
  }
  std::sort(indexes.begin(), indexes.end());
  TracedSymbolList found = t.symbol_list(hilbert ? "Hilbert ranges" : "Z ranges");
  const std::vector<std::pair<int, int>> runs = ranges(indexes);
  for (int k = 0; k < static_cast<int>(runs.size()); k++) {
    const auto [lo, hi] = runs[k];
    std::vector<Cell> cells;
    for (int d = lo; d <= hi; d++) cells.push_back(cell_at(d, order, hilbert));
    auto points = positions(cells);
    if (points.size() == 1) {
      const auto [x, y] = points[0];
      points = {{x - 0.25, y}, {x + 0.25, y}};  // a range of one cell is drawn as a short stroke
    }
    plane.path("range " + std::to_string(k + 1), points, false, "target");
    found.append(hi > lo ? std::to_string(lo) + "-" + std::to_string(hi) : std::to_string(lo));
  }
  return static_cast<int>(runs.size());
}

void run(const Json& input, Tracer& t) {
  t.legend("visited", "Curve");
  t.legend("frontier", "Query");
  t.legend("target", "Range read");
  const int order = static_cast<int>(input["order"].as_int());
  const int n = 1 << order;
  const int px = static_cast<int>(input["point"][0].as_int());
  const int py = static_cast<int>(input["point"][1].as_int());
  const Json spec(Json::Object{{"x_min", -0.5},
                               {"x_max", n - 0.5},
                               {"y_min", -0.5},
                               {"y_max", n - 0.5},
                               {"x_label", "x"},
                               {"y_label", "y"}});
  TracedPlane z_plane = t.plane("Z-order", spec);
  TracedPlane h_plane = t.plane("Hilbert", spec);
  t.note("The grid is " + std::to_string(n) + " by " + std::to_string(n) +
         ". The Z-order curve visits the cells in the order of their interleaved bits");
  const int z_jumps = draw(z_plane, order, false);
  t.set("Z jumps", z_jumps);
  t.note("The Hilbert curve visits the same cells, turning each quadrant so that every step is to a neighbour");
  const int h_jumps = draw(h_plane, order, true);
  t.set("Hilbert jumps", h_jumps);
  z_plane.add(px, py, "P", "diamond");
  h_plane.add(px, py, "P", "diamond");
  std::vector<std::string> rows;
  for (int b = order - 1; b >= 0; b--) rows.push_back("bit " + std::to_string(b));
  TracedGrid table = t.table("encoding", rows, {"x", "y", "Z digit", "Hilbert x", "Hilbert y", "Hilbert digit"});
  for (int level = 0; level < order; level++) {
    const int b = order - 1 - level;
    const int xb = (px >> b) & 1;
    const int yb = (py >> b) & 1;
    table.set(level, X_BIT, xb);
    table.set(level, Y_BIT, yb);
    table.set(level, Z_DIGIT, 2 * yb + xb);
  }
  const int z = z_index(px, py, order);
  t.set("Z index", z);
  t.note("P = (" + std::to_string(px) + ", " + std::to_string(py) +
         "). Its Z index is its digits read top to bottom, two bits each: " + std::to_string(z) +
         ". The Hilbert digits come from the same bits after each level's rotation");
  const int h = hilbert_index(px, py, order, &table);
  t.set("Hilbert index", h);
  const std::vector<int> box = input["query"].as_int_vector();
  const int z_ranges = query(z_plane, box, order, false, t);
  t.set("Z ranges", z_ranges);
  const int h_ranges = query(h_plane, box, order, true, t);
  t.set("Hilbert ranges", h_ranges);
  const std::string unit = z_ranges == 1 ? "range" : "ranges";
  t.note("The query covers " + std::to_string((box[2] - box[0] + 1) * (box[3] - box[1] + 1)) +
         " cells. Read from an index sorted along the curve, it takes " + std::to_string(z_ranges) + " " + unit +
         " on the Z curve and " + std::to_string(h_ranges) + " on the Hilbert curve");
}

ALGOVIZ_TOPIC("geometry/space-filling-curves", run)

}  // namespace
