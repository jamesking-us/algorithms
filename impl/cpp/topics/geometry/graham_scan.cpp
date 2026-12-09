// Graham scan: the convex hull of a set of points, by sorting them around a pivot and scanning.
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

// The squared distance between two points: enough to tell which of two is nearer.
double distance2(const TracedPlane& plane, int a, int b) {
  const double dx = plane.x(b) - plane.x(a);
  const double dy = plane.y(b) - plane.y(a);
  return dx * dx + dy * dy;
}

// The lowest point, and the leftmost of those if several are equally low. It is always a corner.
int lowest(const TracedPlane& plane, const std::vector<int>& points) {
  int best = points[0];
  for (int p : points) {
    if (plane.y(p) < plane.y(best) || (plane.y(p) == plane.y(best) && plane.x(p) < plane.x(best))) {
      best = p;
    }
  }
  return best;
}

// Order two points by the direction in which the pivot sees them, counter-clockwise: negative when
// a comes first. No angle is computed: a comes first exactly when pivot -> a -> b turns left.
int by_angle(const TracedPlane& plane, int pivot, int a, int b) {
  const double turn = cross(plane, pivot, a, b);
  if (turn != 0) return turn > 0 ? -1 : 1;
  // The same direction: the nearer one first, so that the scan meets the farther one later.
  const double near = distance2(plane, pivot, a);
  const double far = distance2(plane, pivot, b);
  if (near != far) return near < far ? -1 : 1;
  return a - b;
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

// Return the corners of the convex hull, counter-clockwise from the lowest point.
std::vector<int> graham_scan(TracedPlane& plane, Tracer& t, const std::vector<int>& points) {
  const int pivot = lowest(plane, points);
  plane.mark(pivot, "pivot");
  std::vector<int> order{pivot};
  for (int p : points) {
    if (p != pivot) order.push_back(p);
  }
  std::stable_sort(order.begin() + 1, order.end(),
                   [&](int a, int b) { return by_angle(plane, pivot, a, b) < 0; });
  plane.path("sorted order", corners(plane, order), true);

  std::vector<int> hull{pivot};  // a stack: the last element is the top
  plane.path("hull", corners(plane, hull), false, "active");
  for (std::size_t k = 1; k < order.size(); k++) {
    const int p = order[k];
    // While the walk does not turn left at the top of the stack, the top is not a corner: pop it.
    while (hull.size() >= 2 && !turns_left(plane, t, hull[hull.size() - 2], hull.back(), p)) {
      plane.mark(hull.back(), "rejected");
      hull.pop_back();
      plane.path("hull", corners(plane, hull), false, "active");
    }
    hull.push_back(p);
    plane.extend("hull", plane.x(p), plane.y(p));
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
  graham_scan(plane, t, points);
}

ALGOVIZ_TOPIC("geometry/graham-scan", run);

}  // namespace
