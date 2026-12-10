// BFGS: a quasi-Newton method that learns the curvature of the function from its own steps.
//
// Keep a matrix H that stands in for the inverse of the Hessian, starting from the identity.
// Each iteration steps along p = −H·g with a backtracking line search, and then corrects H so
// that it maps the change in gradient y back to the step s just taken (H·y = s). No second
// derivative is ever computed, yet near the minimum the steps become Newton steps.
#include <algorithm>
#include <array>
#include <string>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

constexpr double LN10 = 2.302585092994046;
constexpr double ARMIJO = 1e-4;  // the share of the predicted drop a step must achieve
constexpr int MAX_HALVINGS = 40;

using Vec = std::array<double, 2>;
using Mat = std::array<Vec, 2>;

// A surface is [valley, bend]: f = (x − 1)² + valley·(y − bend·x²)².
// With bend 1 and valley 100 it is Rosenbrock's banana; with bend 0 a stretched bowl.
struct Surface {
  double valley, bend;
};

// The function to minimise. Its minimum is 0, at (1, bend).
double value(const Surface& s, double x, double y) {
  const double r = y - s.bend * x * x;
  return (x - 1.0) * (x - 1.0) + s.valley * r * r;
}

Vec gradient(const Surface& s, double x, double y) {
  const double r = y - s.bend * x * x;
  return {2.0 * (x - 1.0) - 4.0 * s.valley * s.bend * x * r, 2.0 * s.valley * r};
}

// Halve the step length from 1 until f drops by at least a small share of what the slope promises.
double line_search(const Surface& s, const Vec& x, const Vec& g, const Vec& p) {
  const double here = value(s, x[0], x[1]);
  const double slope = g[0] * p[0] + g[1] * p[1];  // negative along a downhill direction
  double alpha = 1.0;
  for (int k = 0; k < MAX_HALVINGS; k++) {
    if (value(s, x[0] + alpha * p[0], x[1] + alpha * p[1]) <= here + ARMIJO * alpha * slope) break;
    alpha = alpha / 2.0;
  }
  return alpha;
}

// log₁₀ of the length of the gradient, from its square.
double slope_digits(const Vec& g) {
  const double gg = std::max(g[0] * g[0] + g[1] * g[1], 1e-32);
  return fmath::log(gg) / (2.0 * LN10);
}

// The BFGS update of the inverse Hessian, in place: H ← (I − ρ·s·yᵀ)·H·(I − ρ·y·sᵀ) + ρ·s·sᵀ, ρ = 1 / (yᵀs).
//
// Written out for a symmetric H with v = H·y, this is
// H ← H + (yᵀs + yᵀv)·s·sᵀ / (yᵀs)² − (v·sᵀ + s·vᵀ) / (yᵀs).
// It is skipped, returning false, when yᵀs is not positive: the update would spoil H.
bool update(Mat& h, const Vec& s, const Vec& y) {
  const double sy = s[0] * y[0] + s[1] * y[1];
  if (sy <= 0.0) return false;
  const Vec v{h[0][0] * y[0] + h[0][1] * y[1], h[1][0] * y[0] + h[1][1] * y[1]};
  const double yv = y[0] * v[0] + y[1] * v[1];
  const double grow = (sy + yv) / (sy * sy);
  for (std::size_t i = 0; i < 2; i++) {
    for (std::size_t j = 0; j < 2; j++) {
      h[i][j] = h[i][j] + grow * s[i] * s[j] - (v[i] * s[j] + s[i] * v[j]) / sy;
    }
  }
  return true;
}

void show_h(TracedGrid& table, const Mat& h) {
  for (int i = 0; i < 2; i++) {
    for (int j = 0; j < 2; j++) table.set_real(i, j, h[static_cast<std::size_t>(i)][static_cast<std::size_t>(j)]);
  }
}

// BFGS and steepest descent (with the same line search) from one start, a step each in turn.
Vec race(TracedPlane& plane, TracedGrid& table, TracedPlot& chart, Tracer& t, const Surface& s, const Vec& start,
         double tolerance, int max_steps) {
  const double limit = tolerance * tolerance;
  Vec x = start;
  Vec g = gradient(s, x[0], x[1]);
  Mat h{Vec{1.0, 0.0}, Vec{0.0, 1.0}};
  const int bfgs = plane.add(x[0], x[1], "BFGS");
  plane.path("BFGS trail", {{x[0], x[1]}}, false, "path");
  chart.add("BFGS", 0, slope_digits(g));
  show_h(table, h);

  Vec sd = start;
  Vec sd_g = g;
  const int descent = plane.add(sd[0], sd[1], "steepest descent");
  plane.path("descent trail", {{sd[0], sd[1]}}, false, "visited");
  chart.add("steepest descent", 0, slope_digits(sd_g));

  bool bfgs_running = g[0] * g[0] + g[1] * g[1] >= limit;
  bool descent_running = bfgs_running;
  for (int step = 1; step <= max_steps; step++) {
    if (!bfgs_running && !descent_running) break;
    if (bfgs_running) {
      const Vec p{-(h[0][0] * g[0] + h[0][1] * g[1]), -(h[1][0] * g[0] + h[1][1] * g[1])};
      const double alpha = line_search(s, x, g, p);
      const Vec step_s{alpha * p[0], alpha * p[1]};
      x = Vec{x[0] + step_s[0], x[1] + step_s[1]};
      const Vec new_g = gradient(s, x[0], x[1]);
      const Vec change_y{new_g[0] - g[0], new_g[1] - g[1]};
      g = new_g;
      plane.move(bfgs, x[0], x[1]);
      plane.extend("BFGS trail", x[0], x[1]);
      table.set_real(2, 0, step_s[0]);
      table.set_real(2, 1, step_s[1]);
      table.set_real(3, 0, change_y[0]);
      table.set_real(3, 1, change_y[1]);
      if (update(h, step_s, change_y)) {
        show_h(table, h);
      } else {
        t.note("yᵀs is not positive: keep H as it is");
      }
      chart.add("BFGS", step, slope_digits(g));
      if (g[0] * g[0] + g[1] * g[1] < limit) {
        bfgs_running = false;
        plane.mark(bfgs, "done");
        t.set("BFGS stopped after", step);
      }
    }
    if (descent_running) {
      const Vec p{-sd_g[0], -sd_g[1]};
      const double alpha = line_search(s, sd, sd_g, p);
      sd = Vec{sd[0] + alpha * p[0], sd[1] + alpha * p[1]};
      sd_g = gradient(s, sd[0], sd[1]);
      plane.move(descent, sd[0], sd[1]);
      plane.extend("descent trail", sd[0], sd[1]);
      chart.add("steepest descent", step, slope_digits(sd_g));
      if (sd_g[0] * sd_g[0] + sd_g[1] * sd_g[1] < limit) {
        descent_running = false;
        plane.mark(descent, "done");
        t.set("steepest descent stopped after", step);
      }
    }
  }

  if (bfgs_running || descent_running) t.note("Reached the steps limit, " + std::to_string(max_steps));
  return x;
}

void run(const Json& input, Tracer& t) {
  const Surface s{input["surface"][0].as_double(), input["surface"][1].as_double()};
  TracedPlane plane = t.plane("landscape", input["plane"]);
  plane.set_field(41, 41, [&](double x, double y) { return fmath::log(1.0 + value(s, x, y)); });
  const int answer = plane.add(1.0, s.bend, "minimum", "diamond");
  plane.mark(answer, "target");
  t.legend("path", "BFGS");
  t.legend("visited", "Steepest descent");
  t.note("The colours show log(1 + f); the diamond is the minimum");
  TracedGrid table = t.table("BFGS", {"H row 1", "H row 2", "step s", "gradient change y"}, {"x", "y"});
  TracedPlot chart = t.plot("slope", {"steepest descent", "BFGS"}, "step", "log₁₀ of the slope");
  race(plane, table, chart, t, s, Vec{input["start"][0].as_double(), input["start"][1].as_double()},
       input["tolerance"].as_double(), static_cast<int>(input["max_steps"].as_int()));
}

ALGOVIZ_TOPIC("optimization/bfgs", run)

}  // namespace
