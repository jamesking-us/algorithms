// Monte Carlo estimation: estimate pi by throwing random points at a square and counting how many land inside a quarter circle.
#include <cstdint>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// Points along the arc of radius 1 from (1, 0) to (0, 1), for drawing it.
std::vector<std::pair<double, double>> quarter_circle(int segments) {
  std::vector<std::pair<double, double>> arc;
  for (int k = 0; k <= segments; k++) {
    const double angle = fmath::PI / 2 * k / segments;
    arc.push_back({fmath::cos(angle), fmath::sin(angle)});
  }
  return arc;
}

// Return an estimate of pi from `count` random points in the unit square.
// The quarter circle covers pi/4 of the square, so that is the share of points expected inside it.
double estimate_pi(TracedPlane& plane, TracedPlot& chart, Tracer& t, int count, Prng& prng) {
  int inside = 0;
  double estimate = 0.0;
  for (int thrown = 1; thrown <= count; thrown++) {
    const double x = prng.next_double();
    const double y = prng.next_double();
    const int point = plane.add(x, y);
    if (x * x + y * y <= 1.0) {
      inside++;
      plane.group(point, 0);
    } else {
      plane.group(point, 1);
    }
    estimate = 4.0 * inside / thrown;
    chart.add("estimate", thrown, estimate);
  }
  t.set("points", count);
  t.set("inside", inside);
  t.set("estimate", estimate);
  return estimate;
}

void run(const Json& input, Tracer& t) {
  const int points = static_cast<int>(input["points"].as_int());
  TracedPlane plane = t.plane("square", input["plane"]);
  plane.path("quarter circle", quarter_circle(32));
  TracedPlot chart = t.plot("running estimate", {"estimate", "pi"}, "points", "estimate");
  chart.add("pi", 0, fmath::PI);  // the true value, drawn as a level line to compare against
  chart.add("pi", points, fmath::PI);
  Prng prng(static_cast<std::uint64_t>(input["seed"].as_int()));
  estimate_pi(plane, chart, t, points, prng);
}

ALGOVIZ_TOPIC("mathematics/monte-carlo-estimation", run)

}  // namespace
