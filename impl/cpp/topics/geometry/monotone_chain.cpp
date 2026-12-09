// Andrew's monotone chain: the convex hull from points sorted by x, as a lower and an upper chain.
#include <algorithm>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// Point names: A, B, ..., Z, then A1, B1, ...
std::string name(int i) {
  const std::string letter(1, static_cast<char>('A' + i % 26));
  return i < 26 ? letter : letter + std::to_string(i / 26);
}

// Twice the signed area of the triangle o, a, b. Positive when the walk o -> a -> b turns left
// (counter-clockwise), negative when it turns right, zero when the three points lie on one line.
double cross(const TracedPlane& plane, int o, int a, int b) {
  const double ax = plane.x(a) - plane.x(o);
  const double ay = plane.y(a) - plane.y(o);
  const double bx = plane.x(b) - plane.x(o);
  const double by = plane.y(b) - plane.y(o);
  return ax * by - ay * bx;
}

// The turn test: does the walk a -> b -> c turn left at b?
bool turns_left(TracedPlane& plane, Tracer& t, int a, int b, int c) {
  plane.pair(b, c);
  const double turn = cross(plane, a, b, c);
  t.set("turn", turn > 0 ? "left" : turn < 0 ? "right" : "straight");
  return turn > 0;
}

// Where the points are, for drawing a line through them.
std::vector<std::pair<double, double>> corners(const TracedPlane& plane, const std::vector<int>& points) {
  std::vector<std::pair<double, double>> positions;
  for (int p : points) positions.emplace_back(plane.x(p), plane.y(p));
  return positions;
}

bool contains(const std::vector<int>& points, int p) { return std::find(points.begin(), points.end(), p) != points.end(); }

// Walk the points in the given order, keeping only left turns: one half of the hull.
// A point popped here is ruled out, unless it is in `kept`, the half found before.
std::vector<int> chain(TracedPlane& plane, Tracer& t, const std::vector<int>& order, const std::string& label,
                       const std::vector<int>& kept) {
  std::vector<int> hull;  // a stack: the last element is the top
  for (int p : order) {
    // While the walk does not turn left at the top of the stack, the top is not a corner: pop it.
    while (hull.size() >= 2 && !turns_left(plane, t, hull[hull.size() - 2], hull.back(), p)) {
      if (!contains(kept, hull.back())) plane.mark(hull.back(), "rejected");
      hull.pop_back();
      plane.path(label, corners(plane, hull), false, "active");
    }
    hull.push_back(p);
    if (hull.size() == 1) {
      plane.path(label, corners(plane, hull), false, "active");
    } else {
      plane.extend(label, plane.x(p), plane.y(p));
    }
  }
  plane.path(label, corners(plane, hull), false, "done");
  return hull;
}

// Return the corners of the convex hull, counter-clockwise from the leftmost point.
// The points must be distinct.
std::vector<int> monotone_chain(TracedPlane& plane, Tracer& t, const std::vector<int>& points) {
  // Left to right, and bottom to top where x is the same. Every point has its own place.
  std::vector<int> order = points;
  std::sort(order.begin(), order.end(), [&](int a, int b) {
    if (plane.x(a) != plane.x(b)) return plane.x(a) < plane.x(b);
    if (plane.y(a) != plane.y(b)) return plane.y(a) < plane.y(b);
    return a < b;
  });
  plane.path("sorted order", corners(plane, order));
  std::vector<int> hull;
  if (order.size() <= 1) {
    hull = order;
  } else {
    // The lower hull, left to right; then the upper hull, right to left.
    const std::vector<int> lower = chain(plane, t, order, "lower hull", {});
    plane.mark_all(lower, "done");
    // Points ruled out below may still be corners of the upper hull.
    std::vector<int> left_out;
    for (int p : order) {
      if (!contains(lower, p)) left_out.push_back(p);
    }
    if (!left_out.empty()) plane.mark_all(left_out, "idle");
    const std::vector<int> backwards(order.rbegin(), order.rend());
    const std::vector<int> upper = chain(plane, t, backwards, "upper hull", lower);
    plane.mark_all(upper, "done");
    // Each chain ends where the other starts: drop the repeats.
    hull.assign(lower.begin(), lower.end() - 1);
    hull.insert(hull.end(), upper.begin(), upper.end() - 1);
    plane.path("lower hull", {});
    plane.path("upper hull", {});
  }
  plane.path("sorted order", {});
  plane.path("hull", corners(plane, hull), true, "done");
  t.set("corners", static_cast<int>(hull.size()));
  return hull;
}

void run(const Json& input, Tracer& t) {
  TracedPlane plane = t.plane("plane", input["plane"]);
  std::vector<int> points;
  for (const Json& point : input["points"].as_array()) {
    const std::string label = name(static_cast<int>(points.size()));
    points.push_back(plane.add(point[0].as_double(), point[1].as_double(), label));
  }
  monotone_chain(plane, t, points);
}

ALGOVIZ_TOPIC("geometry/monotone-chain", run);

}  // namespace
