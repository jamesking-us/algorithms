// Half-plane intersection: the region on the left of every one of n directed lines, in O(n log n).
//
// Sort the lines by direction. Then go through them in that order, keeping a deque of the lines
// that still bound the region. A new line can make the corner at either end of the deque
// infeasible: pop that end, and repeat. Finally trim the ends against each other. The corners
// between neighbouring lines in the deque are the corners of the region.
#include <algorithm>
#include <cmath>
#include <numeric>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

constexpr double EPS = 1e-9;  // how far outside a half-plane a point must be to count as outside it

using Point = std::pair<double, double>;

// The points to the left of the directed line through (px, py) with direction (dx, dy).
struct HalfPlane {
  std::string name;
  double px, py, dx, dy;

  // Is (x, y) strictly to the right of the line?
  bool outside(double x, double y) const { return dx * (y - py) - dy * (x - px) < -EPS; }
  bool outside(const Point& p) const { return outside(p.first, p.second); }
};

// Does the direction point into the upper half (angles from 0 up to, not including, 180 degrees)?
bool upper(const HalfPlane& h) { return h.dy > 0 || (h.dy == 0 && h.dx > 0); }

// Order by the angle of the direction, counter-clockwise from the positive x axis, without computing it.
int by_direction(const HalfPlane& a, const HalfPlane& b) {
  if (upper(a) != upper(b)) return upper(a) ? -1 : 1;
  const double turn = a.dx * b.dy - a.dy * b.dx;
  if (turn != 0) return turn > 0 ? -1 : 1;
  return 0;
}

// Where the two lines cross. They must not be parallel.
Point meet(const HalfPlane& a, const HalfPlane& b) {
  const double t = ((b.px - a.px) * b.dy - (b.py - a.py) * b.dx) / (a.dx * b.dy - a.dy * b.dx);
  return {a.px + t * a.dx, a.py + t * a.dy};
}

bool parallel(const HalfPlane& a, const HalfPlane& b) { return a.dx * b.dy - a.dy * b.dx == 0; }

// Two points far along the line either way, so that the drawing, clipped to the plane, crosses it.
std::vector<Point> line_ends(const TracedPlane& plane, const HalfPlane& h) {
  const double span = plane.x_max() - plane.x_min() + plane.y_max() - plane.y_min();
  const double reach = span / std::max(std::abs(h.dx), std::abs(h.dy));
  return {{h.px - reach * h.dx, h.py - reach * h.dy}, {h.px + reach * h.dx, h.py + reach * h.dy}};
}

// Draw the corners between neighbouring lines in the deque: the boundary of the region so far.
void show_chain(TracedPlane& plane, const std::vector<HalfPlane>& deque, bool closed) {
  std::vector<Point> corners;
  for (std::size_t k = 0; k + 1 < deque.size(); k++) corners.push_back(meet(deque[k], deque[k + 1]));
  if (closed) corners.push_back(meet(deque.back(), deque.front()));
  plane.path("region", corners, closed, closed ? "done" : "active");
}

// The area of a polygon whose corners run counter-clockwise (the shoelace formula).
double area(const std::vector<Point>& corners) {
  double twice = 0.0;
  for (std::size_t k = 0; k < corners.size(); k++) {
    const auto [x0, y0] = corners[k];
    const auto [x1, y1] = corners[(k + 1) % corners.size()];
    twice += x0 * y1 - x1 * y0;
  }
  return twice / 2.0;
}

// Report the corners and the area of the region.
std::vector<Point> finish(TracedPlane& plane, Tracer& t, std::vector<Point> corners) {
  if (corners.empty()) plane.path("region", {});
  t.set("corners", static_cast<int>(corners.size()));
  t.set("area", area(corners));
  return corners;
}

// A line no longer bounds the region: grey it out.
void drop(TracedPlane& plane, const HalfPlane& h) { plane.path(h.name, line_ends(plane, h), false, "rejected"); }

// Return the corners of the region inside every half-plane, counter-clockwise; empty if there is none.
std::vector<Point> intersect(TracedPlane& plane, TracedText& text, Tracer& t, const std::vector<HalfPlane>& lines) {
  std::vector<int> order(lines.size());
  std::iota(order.begin(), order.end(), 0);
  std::stable_sort(order.begin(), order.end(), [&](int i, int j) {
    const int c = by_direction(lines[static_cast<std::size_t>(i)], lines[static_cast<std::size_t>(j)]);
    return c != 0 ? c < 0 : i < j;
  });
  std::vector<HalfPlane> deque;
  for (int i : order) {
    const HalfPlane& h = lines[static_cast<std::size_t>(i)];
    plane.path(h.name, line_ends(plane, h), false, "pivot");
    // A corner at either end of the deque that lies outside the new half-plane is cut off.
    while (deque.size() >= 2 && h.outside(meet(deque[deque.size() - 1], deque[deque.size() - 2]))) {
      const HalfPlane last = deque.back();
      deque.pop_back();
      drop(plane, last);
      text.remove(static_cast<int>(deque.size()));
      show_chain(plane, deque, false);
    }
    while (deque.size() >= 2 && h.outside(meet(deque[0], deque[1]))) {
      const HalfPlane first = deque.front();
      deque.erase(deque.begin());
      drop(plane, first);
      text.remove(0);
      show_chain(plane, deque, false);
    }
    if (!deque.empty() && parallel(h, deque.back())) {
      if (h.dx * deque.back().dx + h.dy * deque.back().dy < 0) {
        t.note(h.name + " faces " + deque.back().name + " with nothing between them: the region is empty");
        return finish(plane, t, {});
      }
      if (!h.outside(deque.back().px, deque.back().py)) {
        drop(plane, h);  // the same direction, but further out: it adds nothing
        continue;
      }
      const HalfPlane last = deque.back();  // the same direction, further in: it replaces the last line
      deque.pop_back();
      drop(plane, last);
      text.remove(static_cast<int>(deque.size()));
    }
    deque.push_back(h);
    text.append(h.name);
    plane.path(h.name, line_ends(plane, h), false, "active");
    show_chain(plane, deque, false);
  }

  // The two ends can still cut each other off.
  while (deque.size() >= 3 && deque[0].outside(meet(deque[deque.size() - 1], deque[deque.size() - 2]))) {
    const HalfPlane last = deque.back();
    deque.pop_back();
    drop(plane, last);
    text.remove(static_cast<int>(deque.size()));
    show_chain(plane, deque, false);
  }
  while (deque.size() >= 3 && deque.back().outside(meet(deque[0], deque[1]))) {
    const HalfPlane first = deque.front();
    deque.erase(deque.begin());
    drop(plane, first);
    text.remove(0);
    show_chain(plane, deque, false);
  }
  if (deque.size() < 3 || parallel(deque.back(), deque.front())) {
    t.note("Too few lines are left to close a region: it is empty");
    return finish(plane, t, {});
  }
  std::vector<Point> corners;
  for (std::size_t k = 0; k < deque.size(); k++) corners.push_back(meet(deque[k], deque[(k + 1) % deque.size()]));
  if (area(corners) <= EPS) {
    // The sweep assumes the answer has some area; when the lines only touch, what is left is a sliver of nothing.
    t.note("The lines leave at most a point or a segment: no region");
    return finish(plane, t, {});
  }
  show_chain(plane, deque, true);
  return finish(plane, t, corners);
}

void run(const Json& input, Tracer& t) {
  t.legend("pivot", "Line being added");
  t.legend("active", "Line in the deque");
  t.legend("rejected", "Line dropped");
  t.legend("done", "Region");
  TracedPlane plane = t.plane("plane", input["plane"]);
  std::vector<HalfPlane> lines;
  int k = 0;
  for (const Json& line : input["lines"].as_array()) {
    const double x0 = line[0].as_double();
    const double y0 = line[1].as_double();
    const double x1 = line[2].as_double();
    const double y1 = line[3].as_double();
    HalfPlane h{std::string(1, static_cast<char>('A' + k)), x0, y0, x1 - x0, y1 - y0};
    plane.path(h.name, line_ends(plane, h));
    plane.add((x0 + x1) / 2.0, (y0 + y1) / 2.0, h.name);
    lines.push_back(std::move(h));
    k++;
  }
  // The four sides of the plane, counter-clockwise, keep the region bounded.
  const double x_min = plane.x_min();
  const double x_max = plane.x_max();
  const double y_min = plane.y_min();
  const double y_max = plane.y_max();
  lines.push_back({"s", x_min, y_min, 1.0, 0.0});
  lines.push_back({"e", x_max, y_min, 0.0, 1.0});
  lines.push_back({"n", x_max, y_max, -1.0, 0.0});
  lines.push_back({"w", x_min, y_max, 0.0, -1.0});
  TracedText text = t.text("deque", "");
  intersect(plane, text, t, lines);
}

ALGOVIZ_TOPIC("geometry/half-plane-intersection", run)

}  // namespace
