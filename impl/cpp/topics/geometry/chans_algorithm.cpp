// Chan's algorithm: the convex hull in O(n log h) time, for h corners, by guessing h.
//
// Guess that the hull has at most m corners. Split the points into groups of m, find each group's
// hull by Graham scan, and then wrap the whole set as Jarvis march does, but over the small hulls:
// the next corner is the best of one tangent per small hull, and each tangent is found by binary
// search. If m wrapping steps do not get back to the start, the guess was too small: square it.
#include <algorithm>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

using Positions = std::vector<std::pair<double, double>>;

// Point names: A, B, ..., Z, then A1, B1, ...
std::string name(int i) {
  std::string letter(1, static_cast<char>('A' + i % 26));
  return i < 26 ? letter : letter + std::to_string(i / 26);
}

// Twice the signed area of o, a, b: positive when o -> a -> b turns left, zero when they are in line.
double cross(const TracedPlane& plane, int o, int a, int b) {
  const double ax = plane.x(a) - plane.x(o);
  const double ay = plane.y(a) - plane.y(o);
  const double bx = plane.x(b) - plane.x(o);
  const double by = plane.y(b) - plane.y(o);
  return ax * by - ay * bx;
}

double distance2(const TracedPlane& plane, int a, int b) {
  const double dx = plane.x(b) - plane.x(a);
  const double dy = plane.y(b) - plane.y(a);
  return dx * dx + dy * dy;
}

bool contains(const std::vector<int>& items, int p) { return std::find(items.begin(), items.end(), p) != items.end(); }

// The lowest point, the leftmost of those if several are equally low. It is always a corner.
int lowest(const TracedPlane& plane, const std::vector<int>& points) {
  int best = points[0];
  for (std::size_t k = 1; k < points.size(); k++) {
    const int p = points[k];
    if (plane.y(p) < plane.y(best) || (plane.y(p) == plane.y(best) && plane.x(p) < plane.x(best))) best = p;
  }
  return best;
}

// The corners of the hull of a few points, counter-clockwise from the lowest (see Graham scan).
std::vector<int> graham_scan(const TracedPlane& plane, const std::vector<int>& points) {
  const int pivot = lowest(plane, points);
  auto by_angle = [&](int a, int b) {
    const double turn = cross(plane, pivot, a, b);
    if (turn != 0) return turn > 0;
    const double near = distance2(plane, pivot, a);
    const double far = distance2(plane, pivot, b);
    if (near != far) return near < far;
    return a < b;
  };
  std::vector<int> rest;
  for (int p : points)
    if (p != pivot) rest.push_back(p);
  std::stable_sort(rest.begin(), rest.end(), by_angle);
  std::vector<int> hull{pivot};
  for (int p : rest) {
    while (hull.size() >= 2 && cross(plane, hull[hull.size() - 2], hull.back(), p) <= 0) hull.pop_back();
    hull.push_back(p);
  }
  return hull;
}

// Seen from p, is a a better next corner than b? It is if b lies to its left, or in line but nearer.
bool better(const TracedPlane& plane, int p, int a, int b) {
  const double turn = cross(plane, p, a, b);
  return turn > 0 || (turn == 0 && distance2(plane, p, a) > distance2(plane, p, b));
}

// The corner q of a small hull with the whole hull to the left of p -> q, by binary search.
//
// Walking round the hull, the corners get better (seen from p) up to the tangent and then
// worse: a single valley. Whether a step from corner i to i+1 goes downhill, together with
// whether i beats corner 0, says on which side of the tangent i lies.
int tangent(TracedPlane& plane, const std::vector<int>& hull, int p) {
  const int n = static_cast<int>(hull.size());
  const auto at = std::find(hull.begin(), hull.end(), p);
  if (at != hull.end()) {  // p is a corner of this hull: the next corner round is the tangent
    return hull[static_cast<std::size_t>((at - hull.begin() + 1) % n)];
  }
  auto falls = [&](int i) {
    return better(plane, p, hull[static_cast<std::size_t>((i + 1) % n)], hull[static_cast<std::size_t>(i)]);
  };
  const bool starts_falling = falls(0);
  int lo = 1;  // find the first corner from 1 on that is at or past the tangent; n stands for corner 0
  int hi = n;
  while (lo < hi) {
    const int mid = (lo + hi) / 2;
    plane.pair(p, hull[static_cast<std::size_t>(mid)]);
    bool past;
    if (starts_falling) {
      past = !(falls(mid) && better(plane, p, hull[static_cast<std::size_t>(mid)], hull[0]));
    } else {
      past = !falls(mid) && better(plane, p, hull[static_cast<std::size_t>(mid)], hull[0]);
    }
    if (past) {
      hi = mid;
    } else {
      lo = mid + 1;
    }
  }
  return hull[static_cast<std::size_t>(lo % n)];
}

Positions positions(const TracedPlane& plane, const std::vector<int>& points) {
  Positions out;
  for (int p : points) out.emplace_back(plane.x(p), plane.y(p));
  return out;
}

// Return the corners of the convex hull, counter-clockwise from the lowest point.
std::vector<int> chans_algorithm(TracedPlane& plane, Tracer& t, const std::vector<int>& points) {
  const int n = static_cast<int>(points.size());
  const int start = lowest(plane, points);
  long long m = 4;
  int attempt = 1;
  while (true) {
    m = std::min<long long>(m, n);
    t.set("attempt", attempt);
    t.set("m", m);
    // Split into groups of m points, in input order, and find the hull of each group.
    std::vector<std::vector<int>> groups;
    for (int k = 0; k < n; k += static_cast<int>(m)) {
      groups.emplace_back(points.begin() + k, points.begin() + std::min<long long>(k + m, n));
    }
    std::vector<std::vector<int>> hulls;
    plane.mark_all(points, "idle");
    for (std::size_t g = 0; g < groups.size(); g++) {
      for (int p : groups[g]) plane.group(p, static_cast<int>(g));
      std::vector<int> hull = graham_scan(plane, groups[g]);
      plane.path("group " + std::to_string(g), positions(plane, hull), true);
      std::vector<int> inside;
      for (int p : groups[g])
        if (!contains(hull, p)) inside.push_back(p);
      if (!inside.empty()) plane.mark_all(inside, "rejected");
      hulls.push_back(std::move(hull));
    }

    // Wrap: at most m steps, each taking the best of one tangent per small hull.
    std::vector<int> wrap{start};
    plane.mark(start, "path");
    plane.path("wrap", {{plane.x(start), plane.y(start)}}, false, "active");
    for (long long step = 0; step < m; step++) {
      const int here = wrap.back();
      std::vector<int> candidates;
      for (const std::vector<int>& hull : hulls) candidates.push_back(tangent(plane, hull, here));
      std::vector<int> others;
      for (int q : candidates)
        if (!contains(wrap, q)) others.push_back(q);
      if (!others.empty()) plane.mark_all(others, "frontier");
      int best = candidates[0];
      for (std::size_t k = 1; k < candidates.size(); k++) {
        if (better(plane, here, candidates[k], best)) best = candidates[k];
      }
      if (!others.empty()) plane.mark_all(others, "idle");
      if (best == start) {
        for (std::size_t g = 0; g < groups.size(); g++) plane.path("group " + std::to_string(g), {});
        plane.path("wrap", {});
        plane.path("hull", positions(plane, wrap), true, "done");
        t.set("corners", static_cast<int>(wrap.size()));
        return wrap;
      }
      wrap.push_back(best);
      plane.mark(best, "path");
      plane.extend("wrap", plane.x(best), plane.y(best));
    }

    t.note(std::to_string(m) + " steps and the wrap is still open: the hull has more than " + std::to_string(m) +
           " corners");
    for (std::size_t g = 0; g < groups.size(); g++) plane.path("group " + std::to_string(g), {});
    m = m * m;
    attempt++;
  }
}

void run(const Json& input, Tracer& t) {
  t.legend("rejected", "Inside its group's hull");
  t.legend("frontier", "Tangent from a group");
  t.legend("path", "Corner found");
  t.legend("active", "Wrap so far");
  t.legend("done", "Convex hull");
  TracedPlane plane = t.plane("plane", input["plane"]);
  std::vector<int> points;
  int i = 0;
  for (const Json& point : input["points"].as_array()) {
    points.push_back(plane.add(point[0].as_double(), point[1].as_double(), name(i)));
    i++;
  }
  chans_algorithm(plane, t, points);
}

ALGOVIZ_TOPIC("geometry/chans-algorithm", run)

}  // namespace
