// Welzl's algorithm: the smallest circle around a set of points, in expected linear time.
//
// The points are shuffled, then added one at a time. A point outside the circle so far must lie on
// the new circle, which is found by the same method with that point held on the boundary. Every
// decision is exact: coordinates are whole numbers, and "inside the circle" is the sign of an
// integer determinant. The centre and radius are fractions, turned into floating point only to be
// drawn.
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

constexpr int kSteps = 48;  // corners of the polygon drawn for a circle
constexpr double kTurn = 6.283185307179586 / kSteps;

using Point = std::pair<double, double>;

// A circle around (cx, cy) through (px, py), as a polygon: no square root is needed.
std::vector<Point> circle(double cx, double cy, double px, double py) {
  const double dx = px - cx;
  const double dy = py - cy;
  std::vector<Point> corners;
  for (int k = 0; k < kSteps; k++) {
    const double c = fmath::cos(k * kTurn);
    const double s = fmath::sin(k * kTurn);
    corners.emplace_back(cx + (dx * c - dy * s), cy + (dx * s + dy * c));
  }
  return corners;
}

// The circle is kept as the one, two or three points that lie on it. One point: a circle of
// radius zero. Two: the circle with them at the ends of a diameter. Three: the circle through
// all of them.
class Welzl {
 public:
  Welzl(TracedPlane& plane, Tracer& t, std::vector<std::int64_t> xs, std::vector<std::int64_t> ys)
      : plane_(plane), t_(t), xs_(std::move(xs)), ys_(std::move(ys)) {}

  // Return the one, two or three of the points 0 .. n-1 that lie on their smallest circle.
  std::vector<int> solve(int n) {
    TracedPlane& plane = plane_;
    boundary_ = {0};
    draw();
    plane.mark(0, "visited");
    for (int i = 1; i < n; i++) {
      if (!test(i)) {
        // i is outside the smallest circle of the points before it, so it lies on the
        // smallest circle of them all. Start again with i held on the boundary.
        plane.mark(i, "pivot");
        boundary_ = {i};
        draw();
        for (int j = 0; j < i; j++) {
          if (!test(j)) {
            // Now i and j are both on the boundary.
            plane.mark(j, "pivot");
            boundary_ = {i, j};
            draw();
            for (int k = 0; k < j; k++) {
              if (!test(k)) {
                // Three points fix the circle.
                boundary_ = {i, j, k};
                draw();
              }
            }
            plane.mark(j, "visited");
          }
        }
      }
      plane.mark(i, "visited");
    }
    draw("done");
    return boundary_;
  }

 private:
  // The squared distance between two points.
  std::int64_t distance2(int a, int b) const {
    const std::int64_t dx = x(b) - x(a);
    const std::int64_t dy = y(b) - y(a);
    return dx * dx + dy * dy;
  }

  // Positive when a, b, c run counter-clockwise, negative when clockwise.
  std::int64_t orientation(int a, int b, int c) const {
    return (x(b) - x(a)) * (y(c) - y(a)) - (y(b) - y(a)) * (x(c) - x(a));
  }

  // Positive when d is inside the circle through a, b, c (counter-clockwise), negative outside.
  // The 3-by-3 determinant of the rows (x - dx, y - dy, (x - dx)^2 + (y - dy)^2).
  std::int64_t in_circle(int a, int b, int c, int d) const {
    const std::int64_t adx = x(a) - x(d);
    const std::int64_t ady = y(a) - y(d);
    const std::int64_t bdx = x(b) - x(d);
    const std::int64_t bdy = y(b) - y(d);
    const std::int64_t cdx = x(c) - x(d);
    const std::int64_t cdy = y(c) - y(d);
    const std::int64_t ad = adx * adx + ady * ady;
    const std::int64_t bd = bdx * bdx + bdy * bdy;
    const std::int64_t cd = cdx * cdx + cdy * cdy;
    return adx * (bdy * cd - cdy * bd) - ady * (bdx * cd - cdx * bd) + ad * (bdx * cdy - cdx * bdy);
  }

  // Is p inside the circle, or on it?
  bool contains(int p) const {
    if (boundary_.size() == 1) {
      const int a = boundary_[0];
      return x(p) == x(a) && y(p) == y(a);
    }
    if (boundary_.size() == 2) {
      // Inside the circle on the diameter ab exactly when a and b are seen at a right angle or more.
      const int a = boundary_[0];
      const int b = boundary_[1];
      return (x(p) - x(a)) * (x(p) - x(b)) + (y(p) - y(a)) * (y(p) - y(b)) <= 0;
    }
    const int a = boundary_[0];
    const int b = boundary_[1];
    const int c = boundary_[2];
    const std::int64_t side = in_circle(a, b, c, p);
    return orientation(a, b, c) > 0 ? side >= 0 : side <= 0;
  }

  // Test one point, and show the answer.
  bool test(int p) {
    plane_.probe(p);
    const bool inside = contains(p);
    t_.set("test", std::to_string(p + 1) + (inside ? " is inside" : " is outside"));
    return inside;
  }

  // Show the circle through the boundary points, and its squared radius.
  void draw(const std::string& state = "active") {
    const int a = boundary_[0];
    if (boundary_.size() == 1) {
      if (shown_) {
        plane_.path("circle", {});  // it shrinks to the single point
        shown_ = false;
      }
      t_.set("radius²", 0);
      return;
    }
    double cx = 0;
    double cy = 0;
    double radius2 = 0;
    if (boundary_.size() == 2) {
      const int b = boundary_[1];
      cx = static_cast<double>(x(a) + x(b)) / 2;
      cy = static_cast<double>(y(a) + y(b)) / 2;
      radius2 = static_cast<double>(distance2(a, b)) / 4;
    } else {
      const int b = boundary_[1];
      const int c = boundary_[2];
      // The circumcentre: two exact fractions, one division each.
      const std::int64_t d = 2 * (x(a) * (y(b) - y(c)) + x(b) * (y(c) - y(a)) + x(c) * (y(a) - y(b)));
      const std::int64_t a2 = x(a) * x(a) + y(a) * y(a);
      const std::int64_t b2 = x(b) * x(b) + y(b) * y(b);
      const std::int64_t c2 = x(c) * x(c) + y(c) * y(c);
      const std::int64_t ux = a2 * (y(b) - y(c)) + b2 * (y(c) - y(a)) + c2 * (y(a) - y(b));
      const std::int64_t uy = a2 * (x(c) - x(b)) + b2 * (x(a) - x(c)) + c2 * (x(b) - x(a));
      cx = static_cast<double>(ux) / static_cast<double>(d);
      cy = static_cast<double>(uy) / static_cast<double>(d);
      // The radius is |ab| |bc| |ca| / d, so its square is one exact fraction too.
      const std::int64_t product = distance2(a, b) * distance2(b, c) * distance2(c, a);
      radius2 = static_cast<double>(product) / static_cast<double>(d * d);
    }
    plane_.path("circle", circle(cx, cy, static_cast<double>(x(a)), static_cast<double>(y(a))), true, state);
    shown_ = true;
    t_.set("radius²", radius2);
  }

  std::int64_t x(int p) const { return xs_[static_cast<std::size_t>(p)]; }
  std::int64_t y(int p) const { return ys_[static_cast<std::size_t>(p)]; }

  TracedPlane& plane_;
  Tracer& t_;
  std::vector<std::int64_t> xs_;
  std::vector<std::int64_t> ys_;
  std::vector<int> boundary_;
  bool shown_ = false;  // is a circle on screen?
};

void run(const Json& input, Tracer& t) {
  t.legend("pivot", "Held on the circle");
  t.legend("visited", "Added");
  // Shuffle first, then number the points in the order they will be added.
  const Json::Array& points = input["points"].as_array();
  std::vector<int> order;
  for (int i = 0; i < static_cast<int>(points.size()); i++) order.push_back(i);
  Prng prng(static_cast<std::uint64_t>(input["seed"].as_int()));
  prng.shuffle(order);
  TracedPlane plane = t.plane("plane", input["plane"]);
  std::vector<std::int64_t> xs;
  std::vector<std::int64_t> ys;
  for (std::size_t k = 0; k < order.size(); k++) {
    const Json& point = points[static_cast<std::size_t>(order[k])];
    xs.push_back(point[0].as_int());
    ys.push_back(point[1].as_int());
    plane.add(static_cast<double>(xs.back()), static_cast<double>(ys.back()), std::to_string(k + 1));
  }
  t.note("The points are shuffled, and numbered in the order they are added");
  Welzl search(plane, t, xs, ys);
  const std::vector<int> boundary = search.solve(static_cast<int>(xs.size()));
  plane.mark_all(boundary, "path");
}

ALGOVIZ_TOPIC("geometry/minimum-enclosing-circle", run);

}  // namespace
