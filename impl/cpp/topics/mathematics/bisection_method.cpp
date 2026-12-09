// Bisection method: trap a root between two points where the function has opposite signs, then halve the gap.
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

// Whether two nonzero numbers are both negative or both positive. Comparing signs, unlike p * q > 0, cannot underflow.
bool same_sign(double p, double q) { return (p < 0.0) == (q < 0.0); }

// Return an x within tolerance of a root in [a, b], or nothing if f(a) and f(b) have the same sign.
std::optional<double> bisect(const std::vector<double>& coefficients, double a, double b, double tolerance,
                             int max_steps, TracedPlane& plane, TracedPlot& chart, Tracer& t) {
  double fa = value(coefficients, a);
  double fb = value(coefficients, b);
  const int left = plane.add(a, fa, "a");
  const int right = plane.add(b, fb, "b");
  plane.path("bracket", {{a, 0.0}, {b, 0.0}}, false, "frontier");
  if (fa == 0.0) {
    plane.mark(left, "path");
    return a;
  }
  if (fb == 0.0) {
    plane.mark(right, "path");
    return b;
  }
  if (same_sign(fa, fb)) {
    plane.mark_all({left, right}, "rejected");
    t.note("f(a) and f(b) have the same sign, so nothing says a root lies between them: bisection cannot start");
    return std::nullopt;
  }

  int middle = -1;
  for (int step = 1; step <= max_steps; step++) {
    const double m = a + (b - a) / 2;
    const double fm = value(coefficients, m);
    if (middle < 0) {
      middle = plane.add(m, fm, "m", "diamond");
    } else {
      plane.move(middle, m, fm);
    }
    plane.probe(middle);
    const double error = (b - a) / 2;  // the root lies in [a, b], so it is at most this far from m
    chart.add("error bound", step, fmath::log(error) / fmath::log(10.0));
    t.set("m", m);
    t.set("f(m)", fm);
    t.set("error bound", error);
    if (fm == 0.0 || error <= tolerance) {
      plane.mark(middle, "path");
      return m;
    }
    // The sign test: the root is in whichever half still has a change of sign.
    if (same_sign(fa, fm)) {
      plane.path("dropped half", {{a, 0.0}, {m, 0.0}}, false, "rejected");
      a = m;
      fa = fm;
      plane.move(left, a, fa);
    } else {
      plane.path("dropped half", {{m, 0.0}, {b, 0.0}}, false, "rejected");
      b = m;
      fb = fm;
      plane.move(right, b, fb);
    }
    plane.path("bracket", {{a, 0.0}, {b, 0.0}}, false, "frontier");
  }
  t.note("Out of steps after " + std::to_string(max_steps) + " halvings: the root is somewhere in the bracket");
  return a + (b - a) / 2;
}

void run(const Json& input, Tracer& t) {
  std::vector<double> coefficients;
  for (const Json& c : input["coefficients"].as_array()) {
    coefficients.push_back(c.as_double());
  }
  t.legend("frontier", "Bracket");
  TracedPlane plane = t.plane("curve", input["plane"]);
  const int samples = 48;
  std::vector<std::pair<double, double>> curve;
  for (int k = 0; k <= samples; k++) {
    const double x = plane.x_min() + (plane.x_max() - plane.x_min()) * k / samples;
    curve.push_back({x, value(coefficients, x)});
  }
  plane.path("curve", curve);
  plane.path("axis", {{plane.x_min(), 0.0}, {plane.x_max(), 0.0}});
  TracedPlot chart = t.plot("error", {"error bound"}, "step", "log10 error bound");
  bisect(coefficients, input["a"].as_double(), input["b"].as_double(), input["tolerance"].as_double(),
         static_cast<int>(input["max_steps"].as_int()), plane, chart, t);
}

ALGOVIZ_TOPIC("mathematics/bisection-method", run)

}  // namespace
