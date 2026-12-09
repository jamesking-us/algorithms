// Newton's method: find where a curve crosses zero by following its tangent line, again and again.
#include <cmath>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// The polynomial at x, by Horner's rule. coefficients[k] multiplies x to the power k.
double value(const std::vector<double>& coefficients, double x) {
  double total = 0.0;
  for (int k = static_cast<int>(coefficients.size()) - 1; k >= 0; k--) {
    total = total * x + coefficients[k];
  }
  return total;
}

// The derivative of the polynomial at x: the slope of its tangent line there.
double slope(const std::vector<double>& coefficients, double x) {
  double total = 0.0;
  for (int k = static_cast<int>(coefficients.size()) - 1; k >= 1; k--) {
    total = total * x + k * coefficients[k];
  }
  return total;
}

// Return an x where the polynomial is within tolerance of zero, or nothing if the method does not get there.
std::optional<double> newton(const std::vector<double>& coefficients, double x, double tolerance, int max_steps,
                             TracedPlane& plane, TracedPlot& chart, Tracer& t) {
  for (int step = 0; step <= max_steps; step++) {
    const double y = value(coefficients, x);
    const int point = plane.add(x, y, "x" + std::to_string(step));
    chart.add("estimate", step, x);
    t.set("x", x);
    t.set("f(x)", y);
    if (std::fabs(y) <= tolerance) {
      plane.mark(point, "path");
      return x;
    }
    if (step == max_steps) {
      break;
    }
    const double m = slope(coefficients, x);
    if (m == 0.0) {
      t.note("The tangent here is flat. It never meets the axis, so there is no next estimate.");
      plane.mark(point, "rejected");
      return std::nullopt;
    }
    const double next_x = x - y / m;  // where the tangent line at (x, y) crosses the axis
    plane.path("tangent", {{x, y}, {next_x, 0.0}}, false, "active");
    x = next_x;
  }
  t.note("Still not at a root after " + std::to_string(max_steps) + " steps: give up");
  return std::nullopt;
}

void run(const Json& input, Tracer& t) {
  std::vector<double> coefficients;
  for (const Json& c : input["coefficients"].as_array()) {
    coefficients.push_back(c.as_double());
  }
  TracedPlane plane = t.plane("curve", input["plane"]);
  const int samples = 48;
  std::vector<std::pair<double, double>> curve;
  for (int k = 0; k <= samples; k++) {
    const double x = plane.x_min() + (plane.x_max() - plane.x_min()) * k / samples;
    curve.push_back({x, value(coefficients, x)});
  }
  plane.path("curve", curve);
  plane.path("axis", {{plane.x_min(), 0.0}, {plane.x_max(), 0.0}});
  TracedPlot chart = t.plot("estimates", {"estimate"}, "step", "x");
  newton(coefficients, input["start"].as_double(), input["tolerance"].as_double(),
         static_cast<int>(input["max_steps"].as_int()), plane, chart, t);
}

ALGOVIZ_TOPIC("mathematics/newtons-method", run)

}  // namespace
