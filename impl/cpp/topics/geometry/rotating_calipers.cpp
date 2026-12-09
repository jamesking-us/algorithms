// Rotating calipers: the diameter of a convex polygon, from its antipodal pairs of corners.
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

constexpr double kReach = 64;  // how many edge lengths a caliper line runs each way: far past the picture

// Point names: A, B, ..., Z, then A1, B1, ...
std::string name(int i) {
  const std::string letter(1, static_cast<char>('A' + i % 26));
  return i < 26 ? letter : letter + std::to_string(i / 26);
}

// Twice the signed area of the triangle o, a, b: positive when b is left of the line o -> a.
// For a fixed o and a it grows with b's distance from that line, so it compares distances
// without a square root.
double cross(const TracedPlane& plane, int o, int a, int b) {
  const double ax = plane.x(a) - plane.x(o);
  const double ay = plane.y(a) - plane.y(o);
  const double bx = plane.x(b) - plane.x(o);
  const double by = plane.y(b) - plane.y(o);
  return ax * by - ay * bx;
}

// The squared distance between two points: enough to tell which of two is farther.
double distance2(const TracedPlane& plane, int a, int b) {
  const double dx = plane.x(b) - plane.x(a);
  const double dy = plane.y(b) - plane.y(a);
  return dx * dx + dy * dy;
}

// Finds the two corners of a convex polygon that are farthest apart.
class Calipers {
 public:
  Calipers(TracedPlane& plane, Tracer& t) : plane_(plane), t_(t) {}

  // The corners 0 .. n-1 must be in counter-clockwise order, with no three on one line.
  std::pair<int, int> diameter(int n) {
    if (n == 2) measure(0, 1);
    if (n <= 2) return pair_;
    TracedPlane& plane = plane_;
    int j = 2;  // the first corner past the edge from 0 to 1
    plane.mark(j, "active");
    for (int i = 0; i < n; i++) {
      const int k = (i + 1) % n;
      // One caliper lies along the edge i -> k. Turn the other round to the corner farthest
      // from that edge: the next corner is farther exactly when its triangle is larger.
      caliper("caliper", i, i, k);
      caliper("opposite caliper", j, i, k);
      while (cross(plane, i, k, (j + 1) % n) > cross(plane, i, k, j)) {
        plane.mark(j, "idle");
        j = (j + 1) % n;
        plane.mark(j, "active");
        caliper("opposite caliper", j, i, k);
      }
      // j is antipodal to both ends of the edge: the two calipers touch them.
      measure(i, j);
      measure(k, j);
    }
    plane.mark(j, "idle");
    plane.path("caliper", {});
    plane.path("opposite caliper", {});
    return pair_;
  }

 private:
  // Measure one antipodal pair, and remember it if it is the farthest so far.
  void measure(int a, int b) {
    TracedPlane& plane = plane_;
    plane.pair(a, b);
    const double squared = distance2(plane, a, b);
    measured_++;
    t_.set("pairs measured", measured_);
    if (squared > best_) {
      best_ = squared;
      pair_ = {a, b};
      plane.path("farthest pair", {{plane.x(a), plane.y(a)}, {plane.x(b), plane.y(b)}}, false, "path");
      t_.set("best d²", squared);
    }
  }

  // Draw a line through point `through`, parallel to the edge from i to j.
  void caliper(const std::string& label, int through, int i, int j) {
    TracedPlane& plane = plane_;
    const double dx = plane.x(j) - plane.x(i);
    const double dy = plane.y(j) - plane.y(i);
    const double x = plane.x(through);
    const double y = plane.y(through);
    plane.path(label, {{x - kReach * dx, y - kReach * dy}, {x + kReach * dx, y + kReach * dy}}, false, "pivot");
  }

  TracedPlane& plane_;
  Tracer& t_;
  double best_ = -1;  // the largest squared distance measured so far
  std::pair<int, int> pair_{-1, -1};
  int measured_ = 0;
};

void run(const Json& input, Tracer& t) {
  TracedPlane plane = t.plane("plane", input["plane"]);
  std::vector<std::pair<double, double>> outline;
  for (const Json& corner : input["polygon"].as_array()) {
    const std::string label = name(static_cast<int>(outline.size()));
    plane.add(corner[0].as_double(), corner[1].as_double(), label);
    outline.emplace_back(corner[0].as_double(), corner[1].as_double());
  }
  plane.path("polygon", outline, true);
  Calipers calipers(plane, t);
  const auto [a, b] = calipers.diameter(static_cast<int>(outline.size()));
  if (a >= 0) plane.mark_all({a, b}, "path");
}

ALGOVIZ_TOPIC("geometry/rotating-calipers", run);

}  // namespace
