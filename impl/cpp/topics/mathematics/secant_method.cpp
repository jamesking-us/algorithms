// Secant method: find a root by following the line through the last two estimates to where it crosses zero.
#include <algorithm>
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

// log10 |y|, the size of f(x) as a power of ten: -6 means f(x) is about 0.000001. Zero counts as 1e-16.
double digits(double y) { return fmath::log(std::max(std::fabs(y), 1e-16)) / fmath::log(10.0); }

// Return an x where the polynomial is within tolerance of zero, or nothing if the method does not get there.
std::optional<double> secant(const std::vector<double>& coefficients, double x0, double x1, double tolerance,
                             int max_steps, TracedPlane& plane, TracedPlot& chart, Tracer& t) {
  double f0 = value(coefficients, x0);
  double f1 = value(coefficients, x1);
  int older = plane.add(x0, f0, "x0");
  int newer = plane.add(x1, f1, "x1");
  chart.add("secant", 1, digits(f0));
  chart.add("secant", 2, digits(f1));
  for (int step = 2; step < max_steps + 2; step++) {
    if (std::fabs(f1) <= tolerance) {
      plane.mark(newer, "path");
      return x1;
    }
    if (f1 == f0) {
      t.note("The last two points are level: the line through them never meets the axis");
      plane.mark_all({older, newer}, "rejected");
      return std::nullopt;
    }
    const double x2 = x1 - f1 * (x1 - x0) / (f1 - f0);  // where the line through (x0, f0) and (x1, f1) crosses the axis
    if (std::fabs(x2) > 1e6) {
      t.note("The line through the last two points is nearly level and sends the next estimate far away: give up");
      return std::nullopt;
    }
    plane.path("secant", {{x0, f0}, {x1, f1}, {x2, 0.0}}, false, "active");
    const double f2 = value(coefficients, x2);
    plane.mark(older, "visited");
    older = newer;
    newer = plane.add(x2, f2, "x" + std::to_string(step));
    chart.add("secant", step + 1, digits(f2));
    t.set("x", x2);
    t.set("f(x)", f2);
    x0 = x1;
    f0 = f1;
    x1 = x2;
    f1 = f2;
  }
  if (std::fabs(f1) <= tolerance) {
    plane.mark(newer, "path");
    return x1;
  }
  t.note("Still not at a root after " + std::to_string(max_steps) + " steps: give up");
  return std::nullopt;
}

// Bisection on the same function, for comparison: only how close each midpoint is to a root is drawn.
std::optional<double> bisection(const std::vector<double>& coefficients, double a, double b, double tolerance,
                                int max_steps, TracedPlot& chart) {
  double fa = value(coefficients, a);
  const double fb = value(coefficients, b);
  chart.add("bisection", 1, digits(fa));
  chart.add("bisection", 2, digits(fb));
  for (int step = 1; step <= max_steps; step++) {
    const double m = a + (b - a) / 2;
    const double fm = value(coefficients, m);
    chart.add("bisection", step + 2, digits(fm));
    if (std::fabs(fm) <= tolerance) {
      return m;
    }
    if ((fa < 0.0) == (fm < 0.0)) {
      a = m;
      fa = fm;
    } else {
      b = m;
    }
  }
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
  TracedPlot chart = t.plot("accuracy", {"secant", "bisection"}, "evaluations of f", "log10 |f(x)|");
  const double x0 = input["x0"].as_double();
  const double x1 = input["x1"].as_double();
  const double tolerance = input["tolerance"].as_double();
  secant(coefficients, x0, x1, tolerance, static_cast<int>(input["max_steps"].as_int()), plane, chart, t);
  const double f0 = value(coefficients, x0);
  const double f1 = value(coefficients, x1);
  if (f0 != 0.0 && f1 != 0.0 && (f0 < 0.0) != (f1 < 0.0)) {
    t.note("For comparison, bisection on the same function, starting from the same two points");
    bisection(coefficients, x0, x1, tolerance, static_cast<int>(input["bisection_steps"].as_int()), chart);
  } else {
    t.note("f has the same sign at both starting points, so bisection could not even start from them");
  }
}

ALGOVIZ_TOPIC("mathematics/secant-method", run)

}  // namespace
