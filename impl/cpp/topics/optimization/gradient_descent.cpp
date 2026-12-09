// Gradient descent: walk downhill, each step in proportion to the slope, until the ground is flat.
#include <algorithm>
#include <cmath>
#include <utility>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// A bowl: its lowest point (cx, cy) and how steeply it rises along x (a) and along y (b).
struct Bowl {
  double cx, cy, a, b;
};

// The function to minimise: zero at the bowl's centre and rising in every direction. Lower is better.
double value(const Bowl& bowl, double x, double y) {
  const double dx = x - bowl.cx;
  const double dy = y - bowl.cy;
  return bowl.a * dx * dx + bowl.b * dy * dy;
}

// The slope at a position: how fast the value rises along x and along y. It points uphill.
std::pair<double, double> gradient(const Bowl& bowl, double x, double y) {
  return {2.0 * bowl.a * (x - bowl.cx), 2.0 * bowl.b * (y - bowl.cy)};
}

// Step downhill from the start until the slope is below the tolerance or the steps run out.
std::pair<double, double> gradient_descent(TracedPlane& plane, TracedPlot& chart, Tracer& t, const Bowl& bowl,
                                           std::pair<double, double> start, double rate, double tolerance,
                                           int max_steps) {
  double x = start.first;
  double y = start.second;
  const int guess = plane.add(x, y, "guess");
  plane.path("trail", {{x, y}});
  chart.add("value", 0, value(bowl, x, y));

  for (int step = 1; step <= max_steps; step++) {
    t.set("step", step);
    plane.probe(guess);
    const auto [gx, gy] = gradient(bowl, x, y);
    const double slope = std::sqrt(gx * gx + gy * gy);
    t.set("slope", slope);
    if (slope < tolerance) {
      plane.mark(guess, "done");
      return {x, y};
    }

    // Step against the gradient: downhill, and further where the ground is steeper.
    x = x - rate * gx;
    y = y - rate * gy;
    // A step that would leave the map stops at its edge.
    x = std::min(std::max(x, plane.x_min()), plane.x_max());
    y = std::min(std::max(y, plane.y_min()), plane.y_max());
    plane.move(guess, x, y);
    plane.extend("trail", x, y);
    chart.add("value", step, value(bowl, x, y));
  }

  t.note("Out of steps, and the ground here is still not flat");
  return {x, y};
}

void run(const Json& input, Tracer& t) {
  const Json& shape = input["bowl"];
  const Bowl bowl{shape[0].as_double(), shape[1].as_double(), shape[2].as_double(), shape[3].as_double()};
  TracedPlane plane = t.plane("landscape", input["plane"]);
  plane.set_field(33, 33, [&](double x, double y) { return value(bowl, x, y); }, true);
  t.note("On this landscape lower is better: the aim is the bottom of the bowl");
  TracedPlot chart = t.plot("value", {"value"}, "step", "value");
  gradient_descent(plane, chart, t, bowl, {input["start"][0].as_double(), input["start"][1].as_double()},
                   input["rate"].as_double(), input["tolerance"].as_double(),
                   static_cast<int>(input["max_steps"].as_int()));
}

ALGOVIZ_TOPIC("optimization/gradient-descent", run);

}  // namespace
