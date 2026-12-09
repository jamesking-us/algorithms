// Runge-Kutta methods: follow the solution of y′ = f(t, y) in steps of size h, comparing Euler's method with RK4.
//
// Euler's method moves along the slope at the start of each step. The classical fourth-order Runge-Kutta
// method (RK4) measures the slope four times, at the start, twice at the middle and at the end, and moves
// along a weighted average of them. Halving h divides Euler's error by about 2 and RK4's by about 16.
#include <algorithm>
#include <cmath>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

using Line = std::vector<std::pair<double, double>>;

// y′ = r·y (exponential growth or decay), or y′ = r·y·(1 − y) (logistic growth).
struct Equation {
  std::string kind;
  double rate;
  double t0;
  double y0;

  double slope(double t, double y) const {
    (void)t;  // neither equation depends on t directly
    if (kind == "logistic") {
      return rate * y * (1.0 - y);
    }
    return rate * y;
  }

  // The true solution through (t0, y0), worked out on paper, for measuring the error.
  double exact(double t) const {
    const double growth = fmath::exp(rate * (t - t0));
    if (kind == "logistic") {
      return y0 * growth / (1.0 - y0 + y0 * growth);
    }
    return y0 * growth;
  }
};

// One step along the slope at the start.
double euler_step(const Equation& f, double t, double y, double h) { return y + h * f.slope(t, y); }

// A short line through (t, y) with the given slope, a quarter of a step to either side.
Line slope_mark(double t, double y, double slope, double h) {
  const double reach = h / 4.0;
  return {{t - reach, y - reach * slope}, {t + reach, y + reach * slope}};
}

// One step along a weighted average of four slopes, each drawn as a short line where it was measured.
double rk4_step(const Equation& f, double t, double y, double h, TracedPlane& plane) {
  const double half = h / 2.0;
  const double k1 = f.slope(t, y);
  plane.path("slope k1", slope_mark(t, y, k1, h), false, "active");
  const double k2 = f.slope(t + half, y + half * k1);
  plane.path("slope k2", slope_mark(t + half, y + half * k1, k2, h), false, "active");
  const double k3 = f.slope(t + half, y + half * k2);
  plane.path("slope k3", slope_mark(t + half, y + half * k2, k3, h), false, "active");
  const double k4 = f.slope(t + h, y + h * k3);
  plane.path("slope k4", slope_mark(t + h, y + h * k3, k4, h), false, "active");
  return y + h * (k1 + 2.0 * k2 + 2.0 * k3 + k4) / 6.0;
}

// log10 of the error, so that each step down the chart is one more correct digit. Zero counts as 1e-16.
double log_error(double estimate, double exact) {
  return fmath::log(std::max(std::fabs(estimate - exact), 1e-16)) / fmath::log(10.0);
}

// Take `steps` steps of size h with both methods side by side. Return where each ends.
std::pair<double, double> solve(const Equation& f, double h, int steps, TracedPlane& plane, TracedPlot& chart,
                                Tracer& t) {
  double by_euler = f.y0;
  double by_rk4 = f.y0;
  plane.path("Euler path", {{f.t0, by_euler}}, false, "rejected");
  plane.path("RK4 path", {{f.t0, by_rk4}}, false, "path");
  for (int step = 1; step <= steps; step++) {
    const double start = f.t0 + (step - 1) * h;  // from t0 each time, so that rounding does not pile up
    by_euler = euler_step(f, start, by_euler, h);
    plane.extend("Euler path", start + h, by_euler);
    by_rk4 = rk4_step(f, start, by_rk4, h, plane);
    plane.extend("RK4 path", start + h, by_rk4);
    const double exact = f.exact(f.t0 + step * h);
    t.set("t", f.t0 + step * h);
    t.set("Euler", by_euler);
    t.set("RK4", by_rk4);
    t.set("exact", exact);
    chart.add("Euler", f.t0 + step * h, log_error(by_euler, exact));
    chart.add("RK4", f.t0 + step * h, log_error(by_rk4, exact));
  }
  for (const char* name : {"slope k1", "slope k2", "slope k3", "slope k4"}) {
    plane.path(name, {});
  }
  return {by_euler, by_rk4};
}

void run(const Json& input, Tracer& t) {
  t.legend("rejected", "Euler");
  t.legend("path", "RK4");
  t.legend("active", "RK4's four slopes");
  const Equation f{input["equation"].as_string(), input["rate"].as_double(), input["t0"].as_double(),
                   input["y0"].as_double()};
  const double h = input["step"].as_double();
  const int steps = static_cast<int>(input["steps"].as_int());
  TracedPlane plane = t.plane("solution", input["plane"]);
  const int samples = 64;
  Line curve;
  for (int k = 0; k <= samples; k++) {
    const double time = f.t0 + steps * h * k / samples;
    curve.push_back({time, f.exact(time)});
  }
  plane.path("exact solution", curve);
  TracedPlot chart = t.plot("errors", {"Euler", "RK4"}, "t", "log10 error");
  solve(f, h, steps, plane, chart, t);
}

ALGOVIZ_TOPIC("mathematics/runge-kutta", run)

}  // namespace
