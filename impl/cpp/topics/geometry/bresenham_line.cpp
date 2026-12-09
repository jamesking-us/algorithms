// Bresenham's line: the pixels nearest a straight line, found with integer additions only.
//
// Step one pixel at a time along the axis the line covers more of. An integer error term tracks
// how far the true line has drifted from the pixel being drawn; once the drift passes half a
// pixel, take one step along the other axis too. Everything is doubled so the half is an integer.
#include <cstdlib>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

using Lit = std::vector<std::vector<bool>>;

// Light pixel (x, y) and write the error term into it. y grows upward, so row 0 is the top.
void light(TracedGrid& pixels, Lit& lit, int x, int y, int error) {
  const int r = pixels.rows() - 1 - y;
  pixels.set(r, x, error);
  pixels.mark(r, x, lit[y][x] ? "path" : "done");
  lit[y][x] = true;
}

// Light the pixels of the line from (x0, y0) to (x1, y1), in any of the eight octants. Returns them in order.
std::vector<std::pair<int, int>> bresenham(TracedGrid& pixels, Tracer& t, Lit& lit, int x0, int y0, int x1, int y1) {
  const int dx = std::abs(x1 - x0);
  const int dy = std::abs(y1 - y0);
  const int sx = x1 >= x0 ? 1 : -1;
  const int sy = y1 >= y0 ? 1 : -1;
  // The octant comes down to three choices: which axis is longer, and which way each one runs.
  const bool steep = dy > dx;
  const int major = steep ? dy : dx;
  const int minor = steep ? dx : dy;
  t.set("major axis", steep ? "y" : "x");
  t.set("step", "(" + std::to_string(sx) + ", " + std::to_string(sy) + ")");
  int error = 2 * minor - major;  // twice the drift past the half-pixel mark, measured in units of 1 / major
  int x = x0;
  int y = y0;
  std::vector<std::pair<int, int>> line;
  for (int i = 0; i <= major; i++) {
    t.set("error", error);
    light(pixels, lit, x, y, error);
    line.emplace_back(x, y);
    if (error > 0) {  // the line has drifted more than half a pixel: step along the minor axis as well
      if (steep) {
        x += sx;
      } else {
        y += sy;
      }
      error -= 2 * major;
    }
    error += 2 * minor;
    if (steep) {
      y += sy;
    } else {
      x += sx;
    }
  }
  return line;
}

// Labels for the rows (y, top first) or columns (x) of the screen.
std::vector<std::string> numbers(int count, bool descending) {
  std::vector<std::string> labels;
  for (int k = 0; k < count; k++) labels.push_back(std::to_string(descending ? count - 1 - k : k));
  return labels;
}

void run(const Json& input, Tracer& t) {
  t.legend("done", "Lit");
  t.legend("path", "Lit again");
  t.legend("target", "End point");
  const int width = static_cast<int>(input["width"].as_int());
  const int height = static_cast<int>(input["height"].as_int());
  TracedGrid pixels = t.table("pixels", numbers(height, true), numbers(width, false));
  Lit lit(static_cast<std::size_t>(height), std::vector<bool>(static_cast<std::size_t>(width), false));
  for (const Json& line : input["lines"].as_array()) {
    const std::vector<int> ends = line.as_int_vector();
    t.note("Draw a line from (" + std::to_string(ends[0]) + ", " + std::to_string(ends[1]) + ") to (" +
           std::to_string(ends[2]) + ", " + std::to_string(ends[3]) + ")");
    pixels.mark(height - 1 - ends[3], ends[2], "target");
    bresenham(pixels, t, lit, ends[0], ends[1], ends[2], ends[3]);
  }
}

ALGOVIZ_TOPIC("geometry/bresenham-line", run)

}  // namespace
