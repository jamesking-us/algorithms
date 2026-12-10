// Xiaolin Wu's line: an anti-aliased line that lights two pixels in every column, in proportion.
//
// Step one pixel at a time along the axis the line covers more of, as Bresenham does. In each
// column the true line passes between two pixels; light both, each with the share of the line
// that is nearer to it. The fractional part of the line's height decides the split.
#include <cmath>
#include <cstdlib>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// Add `coverage` of ink to pixel (x, y). y grows upward, so row 0 is the top. Ink already there
// (from another line) is kept: the new ink covers the share of the pixel that is still blank, so a
// pixel never gets brighter than 1.
void plot(TracedGrid& wu, int x, int y, double coverage) {
  const int r = wu.rows() - 1 - y;
  if (coverage <= 0.0 || r < 0 || r >= wu.rows() || x < 0 || x >= wu.cols()) return;
  const double old = wu.get_real(r, x);
  const double brightness = old + coverage - old * coverage;
  wu.set_real(r, x, brightness);
  wu.mark(r, x, brightness >= 0.5 ? "done" : "visited");
}

// Draw the line from (x0, y0) to (x1, y1) into `wu`, and the one-pixel-per-column line into `jagged`.
void wu_line(TracedGrid& wu, TracedGrid& jagged, Tracer& t, int x0, int y0, int x1, int y1) {
  // Walk along the longer axis, left to right. A steep line is drawn with x and y swapped.
  const bool steep = std::abs(y1 - y0) > std::abs(x1 - x0);
  if (steep) {
    std::swap(x0, y0);
    std::swap(x1, y1);
  }
  if (x0 > x1) {
    std::swap(x0, x1);
    std::swap(y0, y1);
  }
  const int dx = x1 - x0;
  const int dy = y1 - y0;
  t.set("gradient", dx != 0 ? static_cast<double>(dy) / dx : 0.0);

  for (int x = x0; x <= x1; x++) {
    // Where the true line crosses this column. The product is a whole number, so the end lands exactly.
    const double y = dx != 0 ? y0 + static_cast<double>(dy * (x - x0)) / dx : static_cast<double>(y0);
    const int below = static_cast<int>(std::floor(y));
    const double fraction = y - below;
    t.set("y", y);
    // The pixel below gets the share the line is far from the one above, and vice versa.
    plot(wu, steep ? below : x, steep ? x : below, 1.0 - fraction);
    plot(wu, steep ? below + 1 : x, steep ? x : below + 1, fraction);
    // Bresenham lights only the nearer of the two pixels, at full brightness.
    const int nearest = fraction > 0.5 ? below + 1 : below;
    const int a = steep ? nearest : x;
    const int b = steep ? x : nearest;
    const int r = jagged.rows() - 1 - b;
    jagged.set(r, a, 1);
    jagged.mark(r, a, "done");
  }
}

void run(const Json& input, Tracer& t) {
  t.legend("done", "Half covered or more");
  t.legend("visited", "Less than half covered");
  const int width = static_cast<int>(input["width"].as_int());
  const int height = static_cast<int>(input["height"].as_int());
  std::vector<std::string> rows;
  for (int y = height - 1; y >= 0; y--) rows.push_back(std::to_string(y));
  std::vector<std::string> cols;
  for (int x = 0; x < width; x++) cols.push_back(std::to_string(x));
  TracedGrid wu = t.table("anti-aliased", rows, cols);
  TracedGrid jagged = t.table("one pixel per column", rows, cols);
  for (const Json& line : input["lines"].as_array()) {
    const int x0 = static_cast<int>(line[0].as_int());
    const int y0 = static_cast<int>(line[1].as_int());
    const int x1 = static_cast<int>(line[2].as_int());
    const int y1 = static_cast<int>(line[3].as_int());
    t.note("Draw a line from (" + std::to_string(x0) + ", " + std::to_string(y0) + ") to (" + std::to_string(x1) +
           ", " + std::to_string(y1) + ")");
    wu_line(wu, jagged, t, x0, y0, x1, y1);
  }
}

ALGOVIZ_TOPIC("geometry/wu-line", run)

}  // namespace
