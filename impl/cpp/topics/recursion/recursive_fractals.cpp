// Recursive fractals: shapes drawn by replacing each piece with smaller copies of the whole, down to a set depth.
//
// The Koch curve replaces a segment with four segments a third as long, the middle two bent out at
// 60 degrees. The Sierpinski triangle replaces a triangle with the three corner triangles of half the
// size. The H-tree draws an H and then a half-size H on each of its four tips.
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

using Point = std::pair<double, double>;

constexpr double THIRD_TURN = fmath::PI / 3;  // 60 degrees

// Draws one fractal on a plane; `t.enter` shows the depth of each call.
class Fractals {
 public:
  Fractals(TracedPlane& plane, Tracer& t) : plane_(plane), t_(t) {}

  int pieces() const { return pieces_; }

  // Draw a Koch curve from (x, y) heading at `angle`; return where it ends.
  Point koch(double x, double y, double angle, double length, int depth) {
    t_.enter("koch", {{"depth", depth}});
    if (depth == 0) {
      // A plain segment: walk `length` in the direction of `angle`.
      const double end_x = x + length * fmath::cos(angle);
      const double end_y = y + length * fmath::sin(angle);
      plane_.extend("curve", end_x, end_y);
      pieces_++;
      t_.set("segments", pieces_);
      t_.exit();
      return {end_x, end_y};
    }
    const double part = length / 3;
    // Straight, turn left 60, turn right 120, turn left 60: four copies a third the size.
    Point at = koch(x, y, angle, part, depth - 1);
    at = koch(at.first, at.second, angle + THIRD_TURN, part, depth - 1);
    at = koch(at.first, at.second, angle - THIRD_TURN, part, depth - 1);
    at = koch(at.first, at.second, angle, part, depth - 1);
    t_.exit();
    return at;
  }

  // Draw the Sierpinski triangle inside the triangle with these three corners.
  void sierpinski(const std::vector<Point>& corners, int depth) {
    t_.enter("sierpinski", {{"depth", depth}});
    if (depth == 0) {
      pieces_++;
      plane_.path("triangle " + std::to_string(pieces_), corners, true, "path");
      t_.set("triangles", pieces_);
      t_.exit();
      return;
    }
    plane_.path("splitting", corners, true, "active");
    const auto [ax, ay] = corners[0];
    const auto [bx, by] = corners[1];
    const auto [cx, cy] = corners[2];
    const Point ab{(ax + bx) / 2, (ay + by) / 2};
    const Point bc{(bx + cx) / 2, (by + cy) / 2};
    const Point ca{(cx + ax) / 2, (cy + ay) / 2};
    // Keep the three corner triangles; the middle one, upside down, is left empty.
    sierpinski({{ax, ay}, ab, ca}, depth - 1);
    sierpinski({ab, {bx, by}, bc}, depth - 1);
    sierpinski({ca, bc, {cx, cy}}, depth - 1);
    t_.exit();
  }

  // Draw an H centred on (x, y), `size` wide and tall, then a smaller H-tree on each of its four tips.
  void h_tree(double x, double y, double size, int depth) {
    t_.enter("h_tree", {{"depth", depth}});
    const double half = size / 2;
    const double west = x - half;
    const double east = x + half;
    const double north = y + half;
    const double south = y - half;
    pieces_++;
    // One stroke: down the left bar, across the middle, up the right bar.
    plane_.path("H " + std::to_string(pieces_),
                {{west, north}, {west, south}, {west, y}, {east, y}, {east, north}, {east, south}}, false,
                depth == 0 ? "path" : "tree");
    t_.set("H shapes", pieces_);
    if (depth > 0) {
      for (const auto& [tip_x, tip_y] : std::vector<Point>{{west, north}, {west, south}, {east, north}, {east, south}}) {
        h_tree(tip_x, tip_y, half, depth - 1);
      }
    }
    t_.exit();
  }

 private:
  TracedPlane& plane_;
  Tracer& t_;
  int pieces_ = 0;  // the smallest pieces drawn so far
};

// Draw the named fractal at this depth, centred on the plane, and return how many smallest pieces it has.
int draw_fractal(TracedPlane& plane, Tracer& t, const std::string& shape, int depth) {
  Fractals fractals(plane, t);
  const double width = plane.x_max() - plane.x_min();
  const double middle_x = plane.x_min() + width / 2;
  const double middle_y = plane.y_min() + (plane.y_max() - plane.y_min()) / 2;
  const double rise = fmath::sin(THIRD_TURN);  // the height of an equilateral triangle with sides of 1
  if (shape == "koch") {
    const double size = width * 8 / 10;
    const double x = middle_x - size / 2;
    const double y = middle_y - size * rise / 6;  // the bump in the middle stands size * rise / 3 high
    plane.extend("curve", x, y);
    fractals.koch(x, y, 0.0, size, depth);
  } else if (shape == "snowflake") {
    // Three Koch curves round a triangle that points down, taken clockwise so that every bump points out.
    const double size = width * 7 / 10;
    const double x = middle_x - size / 2;
    const double y = middle_y + size * rise / 3;
    plane.extend("curve", x, y);
    Point at = fractals.koch(x, y, 0.0, size, depth);
    at = fractals.koch(at.first, at.second, -2 * THIRD_TURN, size, depth);
    fractals.koch(at.first, at.second, 2 * THIRD_TURN, size, depth);
  } else if (shape == "sierpinski") {
    const double size = width * 8 / 10;
    const double left = middle_x - size / 2;
    const double bottom = middle_y - size * rise / 2;
    fractals.sierpinski({{left, bottom}, {left + size, bottom}, {middle_x, bottom + size * rise}}, depth);
    plane.path("splitting", {});
  } else {
    fractals.h_tree(middle_x, middle_y, width * 45 / 100, depth);
  }
  return fractals.pieces();
}

void run(const Json& input, Tracer& t) {
  TracedPlane plane = t.plane("plane", input["plane"]);
  draw_fractal(plane, t, input["shape"].as_string(), static_cast<int>(input["depth"].as_int()));
}

ALGOVIZ_TOPIC("recursion/recursive-fractals", run)

}  // namespace
