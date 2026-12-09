// Jarvis march (gift wrapping): the convex hull of a set of points, found one corner at a time.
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

// Twice the signed area of the triangle o, a, b. Positive when b lies to the left of the line from
// o through a, negative when it lies to the right, zero when the three points lie on one line.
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

// The leftmost point, and the lowest of those if several are equally far left. It is always a corner.
int leftmost(const TracedPlane& plane, const std::vector<int>& points) {
  int best = points[0];
  for (int p : points) {
    if (plane.x(p) < plane.x(best) || (plane.x(p) == plane.x(best) && plane.y(p) < plane.y(best))) {
      best = p;
    }
  }
  return best;
}

// The two ends of the segment from a to b, for drawing it.
std::vector<std::pair<double, double>> edge(const TracedPlane& plane, int a, int b) {
  return {{plane.x(a), plane.y(a)}, {plane.x(b), plane.y(b)}};
}

// Return the corners of the convex hull, counter-clockwise from the leftmost point.
// The points must be distinct.
std::vector<int> jarvis_march(TracedPlane& plane, Tracer& t, const std::vector<int>& points) {
  const int start = leftmost(plane, points);
  std::vector<int> hull{start};
  plane.mark(start, "done");
  plane.path("hull", {{plane.x(start), plane.y(start)}}, false, "done");
  int tests = 0;
  int current = start;
  while (points.size() > 1) {
    // Guess any other point, then let every point to the right of the guessed edge replace the guess.
    int candidate = points[0] != current ? points[0] : points[1];
    plane.path("candidate edge", edge(plane, current, candidate), false, "active");
    for (int q : points) {
      if (q == current || q == candidate) continue;
      plane.pair(candidate, q);
      const double turn = cross(plane, current, candidate, q);
      tests++;
      // On the same line the farther point wins: the nearer one is on the edge, not a corner.
      const bool farther = distance2(plane, current, q) > distance2(plane, current, candidate);
      if (turn < 0 || (turn == 0 && farther)) {
        candidate = q;
        plane.path("candidate edge", edge(plane, current, candidate), false, "active");
      }
    }
    // Nothing lies to the right of this edge, so it is an edge of the hull.
    t.set("turn tests", tests);
    plane.extend("hull", plane.x(candidate), plane.y(candidate));
    if (candidate == start) break;  // wrapped all the way round
    hull.push_back(candidate);
    plane.mark(candidate, "done");
    current = candidate;
  }
  plane.path("candidate edge", {});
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
  jarvis_march(plane, t, points);
}

ALGOVIZ_TOPIC("geometry/jarvis-march", run);

}  // namespace
