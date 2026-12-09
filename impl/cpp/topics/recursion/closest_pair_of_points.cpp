// Closest pair of points by divide and conquer: split with a line, solve each side, check a strip.
#include <algorithm>
#include <limits>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// A square root by Newton's iteration, used only to draw the strip at its true width. The search
// itself never needs one. It is written out, with a fixed number of steps, so that all four
// languages of this site compute exactly the same number.
double square_root(double value) {
  if (value <= 0.0) return 0.0;
  double root = (value + 1.0) / 2.0;  // never below the true root
  for (int step = 0; step < 40; step++) {
    root = (root + value / root) / 2.0;
  }
  return root;
}

// Merge two lists of points that are each in order of y, as merge sort does.
std::vector<int> merge_by_y(const TracedPlane& plane, const std::vector<int>& low, const std::vector<int>& high) {
  std::vector<int> merged;
  std::size_t i = 0;
  std::size_t j = 0;
  while (i < low.size() && j < high.size()) {
    if (plane.y(high[j]) < plane.y(low[i])) {
      merged.push_back(high[j++]);
    } else {
      merged.push_back(low[i++]);
    }
  }
  merged.insert(merged.end(), low.begin() + static_cast<std::ptrdiff_t>(i), low.end());
  merged.insert(merged.end(), high.begin() + static_cast<std::ptrdiff_t>(j), high.end());
  return merged;
}

// Finds the two points of a plane that are nearest to each other.
//
// The points are numbered from left to right, so points lo..hi are a vertical slab of the plane.
// Distances are kept squared: the smaller of two squares belongs to the smaller of two distances,
// so no square root is needed to compare them.
class ClosestPair {
 public:
  ClosestPair(TracedPlane& plane, Tracer& t) : plane_(plane), t_(t) {}

  // The two points that are closest, once solve has run.
  std::pair<int, int> pair() const { return pair_; }

  // Find the closest pair among points lo..hi. Return those points in order of y.
  std::vector<int> solve(int lo, int hi) {
    t_.enter("closest", {{"lo", lo}, {"hi", hi}});
    if (hi - lo < 3) {
      // Two or three points: measure every pair.
      for (int a = lo; a <= hi; a++) {
        for (int b = a + 1; b <= hi; b++) {
          measure(a, b);
        }
      }
      std::vector<int> by_y;
      for (int p = lo; p <= hi; p++) by_y.push_back(p);
      std::stable_sort(by_y.begin(), by_y.end(), [&](int a, int b) { return plane_.y(a) < plane_.y(b); });
      t_.exit();
      return by_y;
    }

    // Divide: a vertical line between the two middle points.
    const int mid = (lo + hi) / 2;
    const double line = (plane_.x(mid) + plane_.x(mid + 1)) / 2.0;
    draw_line(line);
    const std::vector<int> left = solve(lo, mid);
    const std::vector<int> right = solve(mid + 1, hi);
    std::vector<int> by_y = merge_by_y(plane_, left, right);

    // Combine: a closer pair with one point on each side lies within the best distance of the line.
    draw_line(line);
    const double reach = square_root(best_);
    draw_strip(std::max(line - reach, plane_.x(lo)), std::min(line + reach, plane_.x(hi)));
    std::vector<int> strip;
    for (int p : by_y) {
      if ((plane_.x(p) - line) * (plane_.x(p) - line) < best_) strip.push_back(p);
    }
    if (strip.size() >= 2) {
      plane_.mark_all(strip, "active");
      for (std::size_t i = 0; i < strip.size(); i++) {
        // Going up the strip, stop at the first point too far above: the rest are farther still.
        for (std::size_t j = i + 1; j < strip.size(); j++) {
          const double rise = plane_.y(strip[j]) - plane_.y(strip[i]);
          if (rise * rise >= best_) break;
          measure(strip[i], strip[j]);
        }
      }
      plane_.mark_all(strip, "idle");
    }
    t_.exit();
    return by_y;
  }

 private:
  // Measure one pair, and remember it if it is the closest so far.
  void measure(int a, int b) {
    plane_.pair(a, b);
    const double dx = plane_.x(b) - plane_.x(a);
    const double dy = plane_.y(b) - plane_.y(a);
    const double squared = dx * dx + dy * dy;
    if (squared < best_) {
      best_ = squared;
      pair_ = {a, b};
      plane_.path("closest pair", {{plane_.x(a), plane_.y(a)}, {plane_.x(b), plane_.y(b)}}, false, "path");
      t_.set("best squared distance", squared);
    }
  }

  // Show the vertical line that divides the slab being solved.
  void draw_line(double x) {
    plane_.path("dividing line", {{x, plane_.y_min()}, {x, plane_.y_max()}}, false, "pivot");
  }

  // Show the strip around the dividing line as a box from the bottom of the plane to the top.
  void draw_strip(double west, double east) {
    const double low = plane_.y_min();
    const double high = plane_.y_max();
    plane_.path("strip", {{west, low}, {east, low}, {east, high}, {west, high}}, true, "frontier");
  }

  TracedPlane& plane_;
  Tracer& t_;
  double best_ = std::numeric_limits<double>::infinity();  // the smallest squared distance measured so far
  std::pair<int, int> pair_{-1, -1};                       // the two points that are that far apart
};

// Return the closest two of the points 0..count-1, which must be numbered from left to right.
std::pair<int, int> closest_pair(TracedPlane& plane, Tracer& t, int count) {
  ClosestPair search(plane, t);
  if (count >= 2) {
    search.solve(0, count - 1);
    plane.path("dividing line", {});
    plane.path("strip", {});
    plane.mark(search.pair().first, "path");
    plane.mark(search.pair().second, "path");
  }
  return search.pair();
}

void run(const Json& input, Tracer& t) {
  TracedPlane plane = t.plane("plane", input["plane"]);
  // Sort by x first (by y where x is equal), so that a range of point numbers is a vertical slab.
  std::vector<std::pair<double, double>> points;
  for (const Json& point : input["points"].as_array()) {
    points.emplace_back(point[0].as_double(), point[1].as_double());
  }
  std::sort(points.begin(), points.end());
  for (std::size_t i = 0; i < points.size(); i++) {
    plane.add(points[i].first, points[i].second, std::to_string(i));
  }
  t.note("Points are numbered left to right. Distances are compared squared, so no square root is needed");
  closest_pair(plane, t, static_cast<int>(points.size()));
}

ALGOVIZ_TOPIC("recursion/closest-pair-of-points", run);

}  // namespace
