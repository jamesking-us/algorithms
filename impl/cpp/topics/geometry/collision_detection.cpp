// Collision detection between two convex polygons: a quick test on their bounding boxes, then the separating
// axis theorem (SAT) and the Gilbert-Johnson-Keerthi algorithm (GJK).
//
// Two convex shapes are apart exactly when some line separates them, and then one such line is parallel to an
// edge of one of them. SAT projects both polygons onto the normal of every edge: a gap on any axis proves they
// are apart, and if every axis overlaps, the smallest overlap gives the shortest push that separates them.
// GJK asks the same question of the Minkowski difference A - B, the set of all a - b: the shapes meet exactly
// when it contains the origin. It builds a triangle of points of A - B, each found by a support query (the
// point furthest in a direction), always heading towards the origin, until the triangle holds the origin or
// a support point fails to get past it.
#include <algorithm>
#include <cmath>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

using Point = std::pair<double, double>;
using Polygon = std::vector<Point>;

constexpr int MAX_STEPS = 32;  // GJK never needs this many steps on the shapes here; it only guards against looping

// Newton's method from above: each step lands nearer the root, until it stops getting smaller.
double square_root(double x) {
  if (x <= 0.0) return 0.0;
  double r = x > 1.0 ? x : 1.0;
  while (true) {
    const double next = 0.5 * (r + x / r);
    if (next >= r) return r;
    r = next;
  }
}

double dot(const Point& a, const Point& b) { return a.first * b.first + a.second * b.second; }

double cross(const Point& a, const Point& b) { return a.first * b.second - a.second * b.first; }

// The number to two decimal places, written the same way in every language.
std::string decimal(double value) {
  const int hundredths = static_cast<int>(std::abs(value) * 100.0 + 0.5);
  const std::string text = std::to_string(hundredths / 100) + "." + std::to_string(hundredths % 100 / 10) +
                           std::to_string(hundredths % 10);
  return value < 0.0 && hundredths > 0 ? "-" + text : text;
}

struct Box {
  double x0, y0, x1, y1;
};

// The axis-aligned bounding box: least x, least y, greatest x, greatest y.
Box box(const Polygon& poly) {
  Box out{poly[0].first, poly[0].second, poly[0].first, poly[0].second};
  for (const Point& p : poly) {
    out.x0 = std::min(out.x0, p.first);
    out.y0 = std::min(out.y0, p.second);
    out.x1 = std::max(out.x1, p.first);
    out.y1 = std::max(out.y1, p.second);
  }
  return out;
}

// The interval the polygon covers along the axis, in units of the axis's length squared.
std::pair<double, double> projection(const Polygon& poly, const Point& axis) {
  double lo = dot(poly[0], axis), hi = lo;
  for (std::size_t k = 1; k < poly.size(); k++) {
    const double d = dot(poly[k], axis);
    lo = std::min(lo, d);
    hi = std::max(hi, d);
  }
  return {lo, hi};
}

// Project both polygons onto every edge normal. Returns nothing on finding a gap, or else the shortest vector
// that pushes B out of A (zero length when they only touch).
std::optional<Point> sat(const Polygon& a, const Polygon& b, TracedPlane& shapes, TracedGrid& axes, double reach,
                         Tracer& t) {
  std::optional<Point> best;
  int best_row = -1;
  double least = 0.0;  // the shortest push found so far
  const std::pair<std::string, const Polygon*> owners[2] = {{"A", &a}, {"B", &b}};
  for (const auto& [owner, polygon] : owners) {
    const Polygon& poly = *polygon;
    for (std::size_t i = 0; i < poly.size(); i++) {
      const Point& p = poly[i];
      const Point& q = poly[(i + 1) % poly.size()];
      const Point axis{q.second - p.second, p.first - q.first};  // the outward normal of edge p -> q
      const double length2 = dot(axis, axis);
      const double unit = square_root(length2);
      const auto [a_lo, a_hi] = projection(a, axis);
      const auto [b_lo, b_hi] = projection(b, axis);
      const std::string name = owner + std::to_string(i + 1);
      // Distances along the axis are the projections divided by the axis's length.
      const int row = axes.add_row(name);
      axes.set_real(row, 0, a_lo / unit);
      axes.set_real(row, 1, a_hi / unit);
      axes.set_real(row, 2, b_lo / unit);
      axes.set_real(row, 3, b_hi / unit);
      // The axis through the origin, across the plane, with each projection drawn along it.
      const double stretch = reach / unit;
      shapes.path("axis", {{-axis.first * stretch, -axis.second * stretch}, {axis.first * stretch, axis.second * stretch}});
      shapes.path("A on axis",
                  {{axis.first * a_lo / length2, axis.second * a_lo / length2},
                   {axis.first * a_hi / length2, axis.second * a_hi / length2}},
                  false, "frontier");
      shapes.path("B on axis",
                  {{axis.first * b_lo / length2, axis.second * b_lo / length2},
                   {axis.first * b_hi / length2, axis.second * b_hi / length2}},
                  false, "tree");
      // B can leave by moving along the axis either way; the shorter way is the overlap.
      const double forward = a_hi - b_lo, backward = b_hi - a_lo;
      const double overlap = std::min(forward, backward);
      if (overlap < 0.0) {
        axes.set_text(row, 4, "gap");
        axes.mark(row, 4, "rejected");
        t.note("Axis " + name + " shows a gap: a line along edge " + name + " separates the shapes");
        return std::nullopt;
      }
      const double depth = overlap / unit;
      axes.set_real(row, 4, depth);
      if (!best || depth < least) {
        if (best_row >= 0) axes.mark(best_row, 4, "idle");
        least = depth;
        best_row = row;
        axes.mark(row, 4, "path");
        const double sign = forward <= backward ? 1.0 : -1.0;
        best = Point{sign * axis.first * overlap / length2, sign * axis.second * overlap / length2};
      }
    }
  }
  shapes.path("axis", {});
  shapes.path("A on axis", {});
  shapes.path("B on axis", {});
  return best;
}

// The vertex furthest in direction d; ties go to the earlier vertex.
Point support(const Polygon& poly, const Point& d) {
  Point best = poly[0];
  for (std::size_t k = 1; k < poly.size(); k++)
    if (dot(poly[k], d) > dot(best, d)) best = poly[k];
  return best;
}

std::string whole(double x) {
  return x >= 0.0 ? std::to_string(static_cast<int>(x)) : "-" + std::to_string(static_cast<int>(-x));
}

std::string point_text(const Point& p) { return "(" + whole(p.first) + ", " + whole(p.second) + ")"; }

// Whether the closed polygons meet: does A - B contain the origin? Nothing if it gives up after MAX_STEPS.
std::optional<bool> gjk(const Polygon& a, const Polygon& b, TracedPlane& diff, Tracer& t) {
  const auto minkowski = [&](const Point& d) {
    const Point p = support(a, d), q = support(b, {-d.first, -d.second});
    return Point{p.first - q.first, p.second - q.second};
  };
  Point d{1.0, 0.0};
  std::vector<Point> simplex = {minkowski(d)};
  diff.path("simplex", simplex, false, "active");
  if (simplex[0].first == 0.0 && simplex[0].second == 0.0) return true;
  d = {-simplex[0].first, -simplex[0].second};
  for (int step = 0; step < MAX_STEPS; step++) {
    const Point last = simplex.back();
    diff.path("direction", {last, {last.first + d.first * 0.5, last.second + d.second * 0.5}}, false, "frontier");
    const Point p = minkowski(d);
    t.set("support", point_text(p));
    if (dot(p, d) < 0.0) {
      diff.path("direction", {});
      t.note("The furthest point of A - B in that direction stops short of the origin: the shapes are apart");
      return false;
    }
    simplex.push_back(p);
    diff.path("simplex", simplex, simplex.size() == 3, "active");
    if (simplex.size() == 2) {
      const Point q = simplex[0], newest = simplex[1];
      const Point edge{q.first - newest.first, q.second - newest.second};
      const Point to_origin{-newest.first, -newest.second};
      const double turn = cross(edge, to_origin);
      if (turn == 0.0) {  // the origin is on the line through the two points, and between them
        diff.path("direction", {});
        t.note("The origin lies on the segment between the two points: A - B reaches it, so the shapes meet");
        return true;
      }
      d = turn > 0.0 ? Point{-edge.second, edge.first} : Point{edge.second, -edge.first};
    } else {
      const Point c = simplex[0], q = simplex[1], newest = simplex[2];
      const Point to_origin{-newest.first, -newest.second};
      const Point ab{q.first - newest.first, q.second - newest.second};
      const Point ac{c.first - newest.first, c.second - newest.second};
      const Point ab_out = cross(ab, ac) < 0.0 ? Point{-ab.second, ab.first} : Point{ab.second, -ab.first};  // away from c
      const Point ac_out = cross(ac, ab) < 0.0 ? Point{-ac.second, ac.first} : Point{ac.second, -ac.first};  // away from q
      if (dot(ab_out, to_origin) > 0.0) {
        simplex = {q, newest};
        d = ab_out;
      } else if (dot(ac_out, to_origin) > 0.0) {
        simplex = {c, newest};
        d = ac_out;
      } else {
        diff.path("direction", {});
        t.note("The triangle holds the origin: A - B contains it, so the shapes meet");
        return true;
      }
      diff.path("simplex", simplex, false, "active");
    }
  }
  return std::nullopt;
}

// The convex hull, counterclockwise (Andrew's monotone chain).
Polygon hull(Polygon pts) {
  std::sort(pts.begin(), pts.end());
  pts.erase(std::unique(pts.begin(), pts.end()), pts.end());
  if (pts.size() < 3) return pts;
  const auto turns_left = [](const Polygon& chain, const Point& p) {
    const Point& a = chain[chain.size() - 2];
    const Point& b = chain[chain.size() - 1];
    return cross({b.first - a.first, b.second - a.second}, {p.first - a.first, p.second - a.second}) > 0.0;
  };
  Polygon lower, upper;
  for (const Point& p : pts) {
    while (lower.size() >= 2 && !turns_left(lower, p)) lower.pop_back();
    lower.push_back(p);
  }
  for (auto it = pts.rbegin(); it != pts.rend(); ++it) {
    while (upper.size() >= 2 && !turns_left(upper, *it)) upper.pop_back();
    upper.push_back(*it);
  }
  Polygon out(lower.begin(), lower.end() - 1);
  out.insert(out.end(), upper.begin(), upper.end() - 1);
  return out;
}

// A square view around the points and the origin, with a margin.
std::pair<double, double> bounds(const Polygon& points) {
  double lo = 0.0, hi = 0.0;
  for (const auto& [x, y] : points) {
    lo = std::min({lo, x, y});
    hi = std::max({hi, x, y});
  }
  return {lo - 2.0, hi + 2.0};
}

Json square(double lo, double hi) { return Json(Json::Object{{"x_min", lo}, {"x_max", hi}, {"y_min", lo}, {"y_max", hi}}); }

void run(const Json& input, Tracer& t) {
  t.legend("frontier", "A");
  t.legend("tree", "B");
  t.legend("active", "Simplex");
  t.legend("path", "Push-out");
  const auto read = [](const Json& list) {
    Polygon out;
    for (const Json& p : list.as_array()) out.emplace_back(p[0].as_double(), p[1].as_double());
    return out;
  };
  const Polygon a = read(input["a"]), b = read(input["b"]);
  Polygon both = a;
  both.insert(both.end(), b.begin(), b.end());
  const auto [lo, hi] = bounds(both);
  TracedPlane shapes = t.plane("shapes", square(lo, hi));
  shapes.path("A", a, false, "frontier", true);
  shapes.path("B", b, false, "tree", true);

  // Broad phase: boxes are cheap to compare, and boxes that miss each other prove the shapes miss.
  const Box ba = box(a), bb = box(b);
  shapes.path("box A", {{ba.x0, ba.y0}, {ba.x1, ba.y0}, {ba.x1, ba.y1}, {ba.x0, ba.y1}}, true, "frontier");
  shapes.path("box B", {{bb.x0, bb.y0}, {bb.x1, bb.y0}, {bb.x1, bb.y1}, {bb.x0, bb.y1}}, true, "tree");
  if (ba.x1 < bb.x0 || bb.x1 < ba.x0 || ba.y1 < bb.y0 || bb.y1 < ba.y0) {
    t.note("The bounding boxes do not overlap: the shapes cannot touch, and no closer test is needed");
    return;
  }
  t.note("The bounding boxes overlap, so look closer");

  TracedGrid axes = t.table("axes", {}, {"A from", "A to", "B from", "B to", "overlap"});
  const std::optional<Point> push = sat(a, b, shapes, axes, hi - lo, t);
  if (push) {
    const double length2 = dot(*push, *push);
    if (length2 == 0.0) {
      t.note("Every axis overlaps, the least by nothing: the shapes touch");
    } else {
      Polygon moved;
      for (const Point& p : b) moved.emplace_back(p.first + push->first, p.second + push->second);
      shapes.path("push-out", {{0.0, 0.0}, *push}, false, "path");
      shapes.path("B pushed out", moved, true, "path");
      t.note("Every axis overlaps: they collide. Pushing B by (" + decimal(push->first) + ", " + decimal(push->second) +
             "), " + decimal(square_root(length2)) + " long, separates them");
    }
  }

  Polygon all;
  for (const Point& p : a)
    for (const Point& q : b) all.emplace_back(p.first - q.first, p.second - q.second);
  const Polygon differences = hull(all);
  const auto [dlo, dhi] = bounds(differences);
  TracedPlane diff = t.plane("A - B", square(dlo, dhi));
  diff.path("A - B", differences, false, "visited", true);
  const int origin = diff.add(0.0, 0.0, std::string("origin"), "diamond");
  diff.mark(origin, "target");
  t.note("GJK: does A - B contain the origin?");
  const std::optional<bool> met = gjk(a, b, diff, t);
  t.set("GJK", met ? (*met ? "meet" : "apart") : "no answer");
}

ALGOVIZ_TOPIC("geometry/collision-detection", run)

}  // namespace
