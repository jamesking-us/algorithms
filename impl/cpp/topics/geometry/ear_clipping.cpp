// Ear clipping: triangulate a simple polygon by cutting off one ear at a time.
#include <algorithm>
#include <array>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

using Triangle = std::array<int, 3>;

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

// The shoelace formula: positive when the corners run counter-clockwise.
double twice_area(const TracedPlane& plane, const std::vector<int>& corners) {
  double total = 0.0;
  for (std::size_t i = 0; i < corners.size(); i++) {
    const int a = corners[i];
    const int b = corners[(i + 1) % corners.size()];
    total += plane.x(a) * plane.y(b) - plane.x(b) * plane.y(a);
  }
  return total;
}

// Is p inside the counter-clockwise triangle a, b, c, or on its boundary?
bool in_triangle(const TracedPlane& plane, int a, int b, int c, int p) {
  return cross(plane, a, b, p) >= 0 && cross(plane, b, c, p) >= 0 && cross(plane, c, a, p) >= 0;
}

// Where the points are, for drawing a line through them.
std::vector<std::pair<double, double>> corners(const TracedPlane& plane, const std::vector<int>& points) {
  std::vector<std::pair<double, double>> positions;
  for (int p : points) positions.emplace_back(plane.x(p), plane.y(p));
  return positions;
}

// Can the corner polygon[k] be cut off, along the diagonal between its two neighbours?
bool is_ear(TracedPlane& plane, Tracer& t, const std::vector<int>& polygon, int k) {
  const int m = static_cast<int>(polygon.size());
  const int a = polygon[static_cast<std::size_t>((k + m - 1) % m)];
  const int b = polygon[static_cast<std::size_t>(k)];
  const int c = polygon[static_cast<std::size_t>((k + 1) % m)];
  plane.path("candidate", corners(plane, {a, b, c}), true, "active");
  // The polygon must turn left at b, or the triangle lies outside it.
  if (cross(plane, a, b, c) <= 0) {
    t.set("test", name(b) + " is a reflex corner");
    return false;
  }
  // No other corner may lie in the triangle. Only a reflex corner can, so only those are tested.
  for (int i = 0; i < m; i++) {
    const int v = polygon[static_cast<std::size_t>(i)];
    if (v == a || v == b || v == c) continue;
    const int before = polygon[static_cast<std::size_t>((i + m - 1) % m)];
    const int after = polygon[static_cast<std::size_t>((i + 1) % m)];
    if (cross(plane, before, v, after) > 0) continue;  // convex
    plane.pair(b, v);
    if (in_triangle(plane, a, b, c, v)) {
      t.set("test", name(v) + " is inside");
      return false;
    }
  }
  t.set("test", name(b) + " is an ear");
  return true;
}

// Return n - 2 triangles that cover the simple polygon with corners 0 .. n-1, in order.
std::vector<Triangle> ear_clipping(TracedPlane& plane, Tracer& t, int n) {
  std::vector<int> polygon;
  for (int i = 0; i < n; i++) polygon.push_back(i);
  if (twice_area(plane, polygon) < 0) {
    std::reverse(polygon.begin(), polygon.end());
    t.note("The corners run clockwise: walk them the other way, so that the inside is on the left");
  }
  std::vector<Triangle> triangles;
  int k = 0;
  int misses = 0;  // corners tested since the last ear; a simple polygon always has an ear
  while (polygon.size() > 3 && misses < static_cast<int>(polygon.size())) {
    const int m = static_cast<int>(polygon.size());
    plane.mark(polygon[static_cast<std::size_t>(k)], "active");
    if (is_ear(plane, t, polygon, k)) {
      const int a = polygon[static_cast<std::size_t>((k + m - 1) % m)];
      const int b = polygon[static_cast<std::size_t>(k)];
      const int c = polygon[static_cast<std::size_t>((k + 1) % m)];
      triangles.push_back({a, b, c});
      plane.path("triangle " + name(a) + name(b) + name(c), corners(plane, {a, b, c}), true, "done");
      plane.mark(b, "done");
      polygon.erase(polygon.begin() + k);
      plane.path("polygon", corners(plane, polygon), true);
      t.set("triangles", static_cast<int>(triangles.size()));
      k = k % static_cast<int>(polygon.size());  // go on with the corner after the ear
      misses = 0;
    } else {
      plane.mark(polygon[static_cast<std::size_t>(k)], "idle");
      k = (k + 1) % m;
      misses++;
    }
  }
  plane.path("candidate", {});
  if (polygon.size() == 3) {
    const int a = polygon[0];
    const int b = polygon[1];
    const int c = polygon[2];
    triangles.push_back({a, b, c});
    plane.path("triangle " + name(a) + name(b) + name(c), corners(plane, polygon), true, "done");
    t.set("triangles", static_cast<int>(triangles.size()));
  }
  return triangles;
}

void run(const Json& input, Tracer& t) {
  t.legend("done", "Clipped");
  TracedPlane plane = t.plane("plane", input["plane"]);
  std::vector<int> all;
  for (const Json& corner : input["polygon"].as_array()) {
    const std::string label = name(static_cast<int>(all.size()));
    all.push_back(plane.add(corner[0].as_double(), corner[1].as_double(), label));
  }
  const int n = static_cast<int>(all.size());
  plane.path("polygon", corners(plane, all), true);
  ear_clipping(plane, t, n);
  plane.path("polygon", corners(plane, all), true);
}

ALGOVIZ_TOPIC("geometry/ear-clipping", run);

}  // namespace
