// Poisson-disc sampling (Bridson's algorithm): random points, no two closer than r, packed until no more fit.
//
// An active list holds the points that may still have room around them. Repeatedly pick one at random and throw
// up to k candidates into the ring between r and 2r around it. A candidate is kept if no point lies within r of
// it; then it becomes active too. If all k candidates fail, the point is retired. A background grid of cells of
// side r / sqrt(2) holds at most one point per cell, so checking a candidate means looking at the 5 by 5 cells
// around it, not at every point.
#include <algorithm>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

const double TAU = 6.283185307179586;
const double SQRT2 = 1.4142135623730951;

// Twenty-four points round a circle.
std::vector<std::pair<double, double>> ring(double x, double y, double radius) {
  std::vector<std::pair<double, double>> points;
  for (int k = 0; k < 24; k++) {
    points.emplace_back(x + radius * fmath::cos(TAU * k / 24), y + radius * fmath::sin(TAU * k / 24));
  }
  return points;
}

class Sampler {
 public:
  Sampler(TracedPlane& plane, TracedGrid& background, double radius, double cell)
      : plane_(plane),
        background_(background),
        radius_(radius),
        cell_(cell),
        owner_(static_cast<std::size_t>(background.rows()), std::vector<int>(background.cols(), -1)) {}

  // A point closer than r to (x, y), or -1. Only the 5 by 5 cells around its cell can hold one.
  int conflict(double x, double y) const {
    const auto [i, j] = cell_of(x, y);
    const int rows = static_cast<int>(owner_.size());
    const int cols = static_cast<int>(owner_[0].size());
    for (int jj = std::max(j - 2, 0); jj < std::min(j + 3, rows); jj++) {
      for (int ii = std::max(i - 2, 0); ii < std::min(i + 3, cols); ii++) {
        const int q = owner_[jj][ii];
        if (q >= 0) {
          const double dx = plane_.x(q) - x;
          const double dy = plane_.y(q) - y;
          if (dx * dx + dy * dy < radius_ * radius_) {
            return q;
          }
        }
      }
    }
    return -1;
  }

  // Add a point, record it in its background cell and make it active.
  int keep(double x, double y) {
    const int p = plane_.add(x, y);
    const auto [i, j] = cell_of(x, y);
    owner_[j][i] = p;
    background_.set(background_.rows() - 1 - j, i, p);  // the grid's top row is the top of the plane
    plane_.mark(p, "frontier");
    return p;
  }

 private:
  // The background cell (column i, row j counted from the bottom) that holds the position.
  std::pair<int, int> cell_of(double x, double y) const {
    return {static_cast<int>((x - plane_.x_min()) / cell_), static_cast<int>((y - plane_.y_min()) / cell_)};
  }

  TracedPlane& plane_;
  TracedGrid& background_;
  double radius_;
  double cell_;
  std::vector<std::vector<int>> owner_;  // owner_[j][i]: the point in a cell
};

// Bridson's algorithm. Returns the points, in the order they were kept.
std::vector<int> poisson_disc(TracedPlane& plane, TracedGrid& background, Tracer& t, double radius, int tries,
                              Prng& prng) {
  Sampler sampler(plane, background, radius, radius / SQRT2);
  const double width = plane.x_max() - plane.x_min();
  const double height = plane.y_max() - plane.y_min();
  double x = plane.x_min() + prng.next_double() * width;
  double y = plane.y_min() + prng.next_double() * height;
  std::vector<int> points{sampler.keep(x, y)};
  std::vector<int> active{points[0]};
  t.set("active", static_cast<int>(active.size()));
  while (!active.empty()) {
    const int k = prng.next_int(static_cast<int>(active.size()));
    const int p = active[k];
    plane.mark(p, "active");
    plane.path("inner", ring(plane.x(p), plane.y(p), radius), true, "active");
    plane.path("outer", ring(plane.x(p), plane.y(p), 2.0 * radius), true, "active");
    bool found = false;
    std::vector<int> thrown;  // candidates that failed, removed together at the end of the round
    for (int attempt = 0; attempt < tries; attempt++) {
      const double angle = TAU * prng.next_double();
      const double distance = radius * (1.0 + prng.next_double());
      x = plane.x(p) + distance * fmath::cos(angle);
      y = plane.y(p) + distance * fmath::sin(angle);
      if (!(plane.x_min() <= x && x < plane.x_max() && plane.y_min() <= y && y < plane.y_max())) {
        continue;  // outside the plane: a wasted try
      }
      const int q = sampler.conflict(x, y);
      if (q < 0) {
        points.push_back(sampler.keep(x, y));
        active.push_back(points.back());
        found = true;
        break;
      }
      const int candidate = plane.add(x, y);
      plane.pair(candidate, q);  // too close to q
      thrown.push_back(candidate);
    }
    if (!thrown.empty()) {
      plane.remove_all(thrown);
    }
    if (found) {
      plane.mark(p, "frontier");
    } else {
      active[k] = active.back();  // no room around p: retire it
      active.pop_back();
      plane.mark(p, "done");
    }
    t.set("active", static_cast<int>(active.size()));
    t.set("points", static_cast<int>(points.size()));
  }
  plane.path("inner", {});
  plane.path("outer", {});
  return points;
}

void run(const Json& input, Tracer& t) {
  t.legend("frontier", "Active");
  t.legend("active", "Throwing around this point");
  t.legend("done", "Retired: no room left");
  TracedPlane plane = t.plane("plane", input["plane"]);
  const double radius = input["radius"].as_double();
  const int tries = static_cast<int>(input["tries"].as_int());
  const double cell = radius / SQRT2;
  const int cols = static_cast<int>((plane.x_max() - plane.x_min()) / cell) + 1;
  const int rows = static_cast<int>((plane.y_max() - plane.y_min()) / cell) + 1;
  Json::Array cells;
  for (int r = 0; r < rows; r++) {
    cells.emplace_back(std::string(static_cast<std::size_t>(cols), '.'));
  }
  TracedGrid background = t.grid("background", Json(Json::Object{{"cells", Json(std::move(cells))}}));
  t.set("r", radius);
  t.set("k", tries);
  Prng prng(static_cast<std::uint64_t>(input["seed"].as_int()));
  poisson_disc(plane, background, t, radius, tries, prng);
}

ALGOVIZ_TOPIC("simulation/poisson-disc-sampling", run)

}  // namespace
