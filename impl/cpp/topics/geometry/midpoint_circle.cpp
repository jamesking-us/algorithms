// Midpoint circle: the pixels of a circle from one eighth of it, with integer arithmetic only.
//
// Start at the rightmost point and climb, one row per step, until the circle turns 45 degrees.
// In that eighth the circle moves left at most one column per row, so each step asks one
// question: is the point halfway between the two candidate columns inside the circle? An integer
// decision variable answers it, updated by additions alone. The circle's symmetry gives the other
// seven eighths for free.
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// Light pixel (x, y) if it is on the screen. y grows upward, so row 0 is the top.
void light(TracedGrid& pixels, int x, int y, const char* state) {
  if (x >= 0 && x < pixels.cols() && y >= 0 && y < pixels.rows()) {
    pixels.mark(pixels.rows() - 1 - y, x, state);
  }
}

// Light the circle of the given radius around (cx, cy). Returns the offsets computed in the first eighth.
std::vector<std::pair<int, int>> midpoint_circle(TracedGrid& pixels, Tracer& t, int cx, int cy, int radius) {
  int x = radius;
  int y = 0;
  // d = x(x - 1) + (y + 1)^2 - r^2, kept up to date by additions. It is negative exactly when the
  // point halfway between columns x - 1 and x, one row up, is inside the circle.
  int d = 1 - radius;
  std::vector<std::pair<int, int>> eighth;
  while (x >= y) {
    t.set("d", d);
    // The seven mirror images: swap x and y, change their signs.
    const int mirrors[7][2] = {{y, x}, {-y, x}, {-x, y}, {-x, -y}, {-y, -x}, {y, -x}, {x, -y}};
    for (const auto& mirror : mirrors) {
      light(pixels, cx + mirror[0], cy + mirror[1], "done");
    }
    // The pixel the arithmetic chose, last, so that its colour wins where mirror images coincide.
    if (cx + x >= 0 && cx + x < pixels.cols() && cy + y >= 0 && cy + y < pixels.rows()) {
      pixels.set(pixels.rows() - 1 - (cy + y), cx + x, d);
    }
    light(pixels, cx + x, cy + y, "path");
    eighth.emplace_back(x, y);
    y++;
    if (d < 0) {  // the midpoint is inside the circle: stay in this column
      d += 2 * y + 1;
    } else {  // the midpoint is outside: move one column in
      x--;
      d += 2 * (y - x) + 1;
    }
  }
  return eighth;
}

void run(const Json& input, Tracer& t) {
  t.legend("path", "Computed");
  t.legend("done", "Mirrored");
  const int size = static_cast<int>(input["size"].as_int());
  std::vector<std::string> rows;
  std::vector<std::string> cols;
  for (int k = 0; k < size; k++) {
    rows.push_back(std::to_string(size - 1 - k));
    cols.push_back(std::to_string(k));
  }
  TracedGrid pixels = t.table("pixels", rows, cols);
  for (const Json& circle : input["circles"].as_array()) {
    const std::vector<int> c = circle.as_int_vector();
    t.note("Draw a circle of radius " + std::to_string(c[2]) + " around (" + std::to_string(c[0]) + ", " +
           std::to_string(c[1]) + ")");
    midpoint_circle(pixels, t, c[0], c[1], c[2]);
  }
}

ALGOVIZ_TOPIC("geometry/midpoint-circle", run)

}  // namespace
