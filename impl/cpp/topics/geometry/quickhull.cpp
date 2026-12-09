// Quickhull: the convex hull by divide and conquer, splitting at the point farthest from a line.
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

// Twice the signed area of the triangle o, a, b. Positive when b lies to the left of the line
// from o through a, negative when it lies to the right, zero when the three points lie on one line.
double cross(const TracedPlane& plane, int o, int a, int b) {
  const double ax = plane.x(a) - plane.x(o);
  const double ay = plane.y(a) - plane.y(o);
  const double bx = plane.x(b) - plane.x(o);
  const double by = plane.y(b) - plane.y(o);
  return ax * by - ay * bx;
}

// How far r lies in the direction from p to q, times the length of pq: a dot product.
double along(const TracedPlane& plane, int p, int q, int r) {
  return (plane.x(r) - plane.x(p)) * (plane.x(q) - plane.x(p)) + (plane.y(r) - plane.y(p)) * (plane.y(q) - plane.y(p));
}

// The points strictly to the right of the line from p to q.
std::vector<int> right_of(const TracedPlane& plane, int p, int q, const std::vector<int>& points) {
  std::vector<int> right;
  for (int r : points) {
    if (cross(plane, p, q, r) < 0) right.push_back(r);
  }
  return right;
}

bool contains(const std::vector<int>& points, int p) { return std::find(points.begin(), points.end(), p) != points.end(); }

// Where the points are, for drawing a line through them.
std::vector<std::pair<double, double>> corners(const TracedPlane& plane, const std::vector<int>& points) {
  std::vector<std::pair<double, double>> positions;
  for (int p : points) positions.emplace_back(plane.x(p), plane.y(p));
  return positions;
}

// Builds the hull as a counter-clockwise list of corners, inserting each new corner where it belongs.
class Quickhull {
 public:
  Quickhull(TracedPlane& plane, Tracer& t) : plane_(plane), t_(t) {}

  std::vector<int> hull;
  int discarded = 0;

  // Find the corners between p and q. `outside` holds the points right of p -> q, beyond the hull so far.
  void find(int p, int q, const std::vector<int>& outside) {
    if (outside.empty()) return;  // p -> q is an edge of the hull
    TracedPlane& plane = plane_;
    t_.enter("find", {{"p", name(p)}, {"q", name(q)}});
    plane.path("dividing line", corners(plane, {p, q}), false, "pivot");
    // The point farthest from the line. The cross product is its distance times |pq|, so no
    // square root is needed. On a tie, the one nearer p: a corner, not a point between two.
    int far = outside[0];
    for (std::size_t k = 1; k < outside.size(); k++) {
      const int r = outside[k];
      plane.pair(far, r);
      const double gain = cross(plane, q, p, r) - cross(plane, q, p, far);
      if (gain > 0 || (gain == 0 && along(plane, p, q, r) < along(plane, p, q, far))) far = r;
    }
    plane.mark(far, "done");
    hull.insert(std::find(hull.begin(), hull.end(), p) + 1, far);
    plane.path("hull", corners(plane, hull), true, "active");

    // Nothing inside the triangle p, far, q can be a corner. Everything else lies beyond one
    // of its two outer sides, and is searched from that side.
    plane.path("triangle", corners(plane, {p, far, q}), true, "frontier");
    const std::vector<int> first = right_of(plane, p, far, outside);
    const std::vector<int> second = right_of(plane, far, q, outside);
    std::vector<int> inside;
    for (int r : outside) {
      if (r != far && !contains(first, r) && !contains(second, r)) inside.push_back(r);
    }
    if (!inside.empty()) {
      plane.mark_all(inside, "rejected");
      discarded += static_cast<int>(inside.size());
      t_.set("discarded", discarded);
    }
    plane.path("triangle", {});
    find(p, far, first);
    find(far, q, second);
    t_.exit();
  }

 private:
  TracedPlane& plane_;
  Tracer& t_;
};

// Return the corners of the convex hull, counter-clockwise from the leftmost point.
// The points must be distinct.
std::vector<int> quickhull(TracedPlane& plane, Tracer& t, const std::vector<int>& points) {
  // The leftmost and the rightmost point (the lowest and the highest on a tie) are corners.
  int a = points[0];
  int b = points[0];
  for (int p : points) {
    if (plane.x(p) < plane.x(a) || (plane.x(p) == plane.x(a) && plane.y(p) < plane.y(a))) a = p;
    if (plane.x(p) > plane.x(b) || (plane.x(p) == plane.x(b) && plane.y(p) > plane.y(b))) b = p;
  }
  Quickhull search(plane, t);
  search.hull = {a};
  plane.mark(a, "done");
  if (b != a) {
    search.hull.push_back(b);
    plane.mark(b, "done");
    plane.path("hull", corners(plane, search.hull), true, "active");
    // The line from a to b splits the rest: below it, then above it on the way back.
    const std::vector<int> below = right_of(plane, a, b, points);
    const std::vector<int> above = right_of(plane, b, a, points);
    std::vector<int> between;
    for (int r : points) {
      if (r != a && r != b && !contains(below, r) && !contains(above, r)) between.push_back(r);
    }
    if (!between.empty()) {
      plane.mark_all(between, "rejected");  // on the line itself, between two corners
      search.discarded = static_cast<int>(between.size());
      t.set("discarded", search.discarded);
    }
    search.find(a, b, below);
    search.find(b, a, above);
    plane.path("dividing line", {});
  }
  plane.path("hull", corners(plane, search.hull), true, "done");
  t.set("corners", static_cast<int>(search.hull.size()));
  return search.hull;
}

void run(const Json& input, Tracer& t) {
  TracedPlane plane = t.plane("plane", input["plane"]);
  std::vector<int> points;
  for (const Json& point : input["points"].as_array()) {
    const std::string label = name(static_cast<int>(points.size()));
    points.push_back(plane.add(point[0].as_double(), point[1].as_double(), label));
  }
  quickhull(plane, t, points);
}

ALGOVIZ_TOPIC("geometry/quickhull", run);

}  // namespace
