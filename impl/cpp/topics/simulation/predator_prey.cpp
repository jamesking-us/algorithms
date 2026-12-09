// The Lotka-Volterra equations: prey that breed and predators that eat them, integrated with RK4.
//
// With x prey and y predators, x' = alpha * x - beta * x * y (prey breed and are eaten) and
// y' = delta * x * y - gamma * y (predators grow by eating and die off). Neither population settles: plenty of prey
// feeds the predators, the predators eat the prey down, then starve, and the prey recover. In the phase plane of
// (x, y) every solution is a closed orbit round the equilibrium (gamma / delta, alpha / beta), because the quantity
// V = delta * x - gamma * ln x + beta * y - alpha * ln y never changes. Each step of the classical fourth-order
// Runge-Kutta method (RK4) samples the slope four times; Euler's method, shown for comparison, samples it once and
// spirals outwards.
#include <tuple>
#include <utility>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// The four rates of the Lotka-Volterra equations.
struct Model {
  double alpha, beta, gamma, delta;

  // (x', y'): how fast prey and predators change.
  std::pair<double, double> slope(double x, double y) const {
    return {alpha * x - beta * x * y, delta * x * y - gamma * y};
  }

  // V = delta * x - gamma * ln x + beta * y - alpha * ln y, the same all along an exact orbit.
  double conserved(double x, double y) const {
    return delta * x - gamma * fmath::log(x) + beta * y - alpha * fmath::log(y);
  }
};

// One step along a weighted average of the slopes at the start, twice at the middle and at the end.
std::pair<double, double> rk4_step(const Model& f, double x, double y, double h) {
  const auto [kx1, ky1] = f.slope(x, y);
  const auto [kx2, ky2] = f.slope(x + h / 2.0 * kx1, y + h / 2.0 * ky1);
  const auto [kx3, ky3] = f.slope(x + h / 2.0 * kx2, y + h / 2.0 * ky2);
  const auto [kx4, ky4] = f.slope(x + h * kx3, y + h * ky3);
  return {x + h / 6.0 * (kx1 + 2.0 * kx2 + 2.0 * kx3 + kx4), y + h / 6.0 * (ky1 + 2.0 * ky2 + 2.0 * ky3 + ky4)};
}

// Show V, which is only defined while both populations are positive.
void show_conserved(Tracer& t, const char* name, const Model& f, double x, double y) {
  if (x > 0.0 && y > 0.0) {
    t.set(name, f.conserved(x, y));
  }
}

// One step along the slope at the start.
std::pair<double, double> euler_step(const Model& f, double x, double y, double h) {
  const auto [kx, ky] = f.slope(x, y);
  return {x + h * kx, y + h * ky};
}

// Take `steps` steps of size h from (x, y), drawing the populations over time and the orbit in the phase plane.
// With `euler`, also follow Euler's method from the same start. Returns where RK4 ends.
std::pair<double, double> simulate(const Model& f, double x, double y, double h, int steps, bool euler,
                                   TracedPlane& plane, TracedPlot& chart, Tracer& t) {
  const int now = plane.add(x, y, "now");
  plane.path("RK4 orbit", {{x, y}}, false, "path");
  chart.add("prey", 0, x);
  chart.add("predators", 0, y);
  show_conserved(t, "V (RK4)", f, x, y);
  double ex = x;
  double ey = y;
  if (euler) {
    plane.path("Euler orbit", {{ex, ey}}, false, "pivot");
  }
  for (int step = 1; step <= steps; step++) {
    std::tie(x, y) = rk4_step(f, x, y, h);
    plane.extend("RK4 orbit", x, y);
    plane.move(now, x, y);
    chart.add("prey", step * h, x);
    chart.add("predators", step * h, y);
    show_conserved(t, "V (RK4)", f, x, y);
    if (euler) {
      std::tie(ex, ey) = euler_step(f, ex, ey, h);
      plane.extend("Euler orbit", ex, ey);
      show_conserved(t, "V (Euler)", f, ex, ey);
    }
  }
  return {x, y};
}

void run(const Json& input, Tracer& t) {
  t.legend("path", "RK4 orbit");
  t.legend("pivot", "Euler orbit");
  const Model f{input["alpha"].as_double(), input["beta"].as_double(), input["gamma"].as_double(),
                input["delta"].as_double()};
  TracedPlane plane = t.plane("phase plane", input["plane"]);
  plane.add(f.gamma / f.delta, f.alpha / f.beta, "equilibrium", "diamond");
  TracedPlot chart = t.plot("populations", {"prey", "predators"}, "time", "population");
  const double h = input["step"].as_double();
  t.set("h", h);
  simulate(f, input["prey"].as_double(), input["predators"].as_double(), h, static_cast<int>(input["steps"].as_int()),
           input["euler"].as_bool(), plane, chart, t);
}

ALGOVIZ_TOPIC("simulation/predator-prey", run)

}  // namespace
