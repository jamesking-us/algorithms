// Newton's method for minimization: model the function by its quadratic bowl and jump to the bottom.
//
// At each point take the gradient g and the Hessian H (the second derivatives) and solve
// H·d = −g for the step d. Near a minimum this squares the error at every step. Where H is not
// positive definite the bowl is a saddle or a cap and the jump goes the wrong way; the damped
// version then adds a multiple of the identity to H, and halves the step until f goes down.
#include <algorithm>
#include <array>
#include <string>
#include <tuple>
#include <utility>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

constexpr double LN10 = 2.302585092994046;
constexpr int MAX_HALVINGS = 30;

// A surface is [well, pull, valley, bend]:
// f = well·(x² − 1)² + pull·(x − 1)² + valley·(y − bend·x²)²
// a double well in x, a pull towards x = 1, and a valley along the curve y = bend·x².
struct Surface {
  double well, pull, valley, bend;
};

// The function to minimise. Lower is better.
double value(const Surface& s, double x, double y) {
  const double w = x * x - 1.0;
  const double r = y - s.bend * x * x;
  return s.well * w * w + s.pull * (x - 1.0) * (x - 1.0) + s.valley * r * r;
}

// The first derivatives: which way and how steeply f rises.
std::pair<double, double> gradient(const Surface& s, double x, double y) {
  const double r = y - s.bend * x * x;
  const double gx = 4.0 * s.well * x * (x * x - 1.0) + 2.0 * s.pull * (x - 1.0) - 4.0 * s.valley * s.bend * x * r;
  const double gy = 2.0 * s.valley * r;
  return {gx, gy};
}

// The second derivatives (hxx, hxy, hyy): how the slope itself changes. H is symmetric.
std::array<double, 3> hessian(const Surface& s, double x, double y) {
  const double r = y - s.bend * x * x;
  const double hxx = s.well * (12.0 * x * x - 4.0) + 2.0 * s.pull - 4.0 * s.valley * s.bend * r +
                     8.0 * s.valley * s.bend * s.bend * x * x;
  const double hxy = -4.0 * s.valley * s.bend * x;
  const double hyy = 2.0 * s.valley;
  return {hxx, hxy, hyy};
}

// What the quadratic model looks like, from the signs of det H and hxx.
std::string shape(double hxx, double hxy, double hyy) {
  const double det = hxx * hyy - hxy * hxy;
  if (det > 0) return hxx > 0 ? "positive definite: a bowl" : "negative definite: a cap";
  return det < 0 ? "indefinite: a saddle" : "singular: a trough";
}

// log₁₀ of the length of the gradient, from its square, so that no square root is needed.
double slope_digits(double gx, double gy) {
  const double gg = std::max(gx * gx + gy * gy, 1e-32);
  return fmath::log(gg) / (2.0 * LN10);
}

double clamp(double v, double low, double high) { return std::min(std::max(v, low), high); }

void show(TracedGrid& table, int row, double a, double b) {
  table.set_real(row, 0, a);
  table.set_real(row, 1, b);
}

// Newton's method and gradient descent from the same start, a step each in turn. Returns Newton's point.
std::pair<double, double> race(TracedPlane& plane, TracedGrid& table, TracedPlot& chart, Tracer& t, const Surface& s,
                               double start_x, double start_y, bool damped, double rate, double tolerance,
                               int max_steps) {
  const double limit = tolerance * tolerance;  // compare squared lengths, so no square root is needed
  double x = start_x;
  double y = start_y;
  const int newton = plane.add(x, y, "Newton");
  plane.path("Newton trail", {{x, y}}, false, "path");
  double gd_x = start_x;
  double gd_y = start_y;
  const int descent = plane.add(gd_x, gd_y, "gradient descent");
  plane.path("descent trail", {{gd_x, gd_y}}, false, "visited");
  auto [gx, gy] = gradient(s, x, y);
  chart.add("Newton", 0, slope_digits(gx, gy));
  chart.add("gradient descent", 0, slope_digits(gx, gy));
  bool newton_running = gx * gx + gy * gy >= limit;
  bool descent_running = newton_running;

  for (int step = 1; step <= max_steps; step++) {
    if (!newton_running && !descent_running) break;
    t.set("step", step);
    if (newton_running) {
      plane.probe(newton);
      std::tie(gx, gy) = gradient(s, x, y);
      auto [hxx, hxy, hyy] = hessian(s, x, y);
      show(table, 0, gx, gy);
      show(table, 1, hxx, hxy);
      show(table, 2, hxy, hyy);
      t.set("Hessian", shape(hxx, hxy, hyy));
      // Damping: shift H by a multiple of the identity until it is a bowl.
      double shift = 0.0;
      if (damped) {
        while (!(hxx + shift > 0 && (hxx + shift) * (hyy + shift) - hxy * hxy > 0)) {
          shift = shift == 0.0 ? 1.0 : 2.0 * shift;
        }
        t.set("shift", shift);
      }
      const double a = hxx + shift;
      const double d = hyy + shift;
      const double det = a * d - hxy * hxy;
      if (det == 0.0) {
        t.note("The Hessian is singular: H·d = −g has no single solution");
        newton_running = false;
      } else {
        // Solve H·d = −g by Cramer's rule.
        const double dx = -(d * gx - hxy * gy) / det;
        const double dy = -(a * gy - hxy * gx) / det;
        show(table, 3, dx, dy);
        double alpha = 1.0;
        if (damped) {  // halve the step until f goes down
          const double here = value(s, x, y);
          int halvings = 0;
          while (value(s, x + alpha * dx, y + alpha * dy) > here && halvings < MAX_HALVINGS) {
            alpha = alpha / 2.0;
            halvings++;
          }
          t.set("step length", alpha);
        }
        const double nx = clamp(x + alpha * dx, plane.x_min(), plane.x_max());
        const double ny = clamp(y + alpha * dy, plane.y_min(), plane.y_max());
        plane.path("Newton step", {{x, y}, {nx, ny}}, false, "frontier");
        x = nx;
        y = ny;
        plane.move(newton, x, y);
        plane.extend("Newton trail", x, y);
        std::tie(gx, gy) = gradient(s, x, y);
        chart.add("Newton", step, slope_digits(gx, gy));
        if (gx * gx + gy * gy < limit) {
          newton_running = false;
          plane.path("Newton step", {});
          const auto [cxx, cxy, cyy] = hessian(s, x, y);
          t.set("Hessian", shape(cxx, cxy, cyy));
          plane.mark(newton, cxx * cyy - cxy * cxy > 0 && cxx > 0 ? "done" : "rejected");
          t.set("Newton stopped after", step);
        }
      }
    }
    if (descent_running) {
      std::tie(gx, gy) = gradient(s, gd_x, gd_y);
      gd_x = clamp(gd_x - rate * gx, plane.x_min(), plane.x_max());
      gd_y = clamp(gd_y - rate * gy, plane.y_min(), plane.y_max());
      plane.move(descent, gd_x, gd_y);
      plane.extend("descent trail", gd_x, gd_y);
      std::tie(gx, gy) = gradient(s, gd_x, gd_y);
      chart.add("gradient descent", step, slope_digits(gx, gy));
      if (gx * gx + gy * gy < limit) {
        descent_running = false;
        plane.mark(descent, "done");
        t.set("gradient descent stopped after", step);
      }
    }
  }

  if (newton_running || descent_running) t.note("Reached the steps limit, " + std::to_string(max_steps));
  return {x, y};
}

void run(const Json& input, Tracer& t) {
  const Json& given = input["surface"];
  const Surface s{given[0].as_double(), given[1].as_double(), given[2].as_double(), given[3].as_double()};
  TracedPlane plane = t.plane("landscape", input["plane"]);
  plane.set_field(41, 41, [&](double x, double y) { return fmath::log(1.0 + value(s, x, y)); });
  t.legend("path", "Newton's method");
  t.legend("visited", "Gradient descent");
  t.legend("frontier", "Newton step");
  t.legend("done", "Minimum");
  t.legend("rejected", "Not a minimum");
  t.note("The colours show log(1 + f), so that the floor of a deep valley stands out");
  TracedGrid table = t.table("Newton", {"gradient g", "Hessian row 1", "Hessian row 2", "step d"}, {"x", "y"});
  TracedPlot chart = t.plot("slope", {"gradient descent", "Newton"}, "step", "log₁₀ of the slope");
  race(plane, table, chart, t, s, input["start"][0].as_double(), input["start"][1].as_double(),
       input["damped"].as_bool(), input["rate"].as_double(), input["tolerance"].as_double(),
       static_cast<int>(input["max_steps"].as_int()));
}

ALGOVIZ_TOPIC("optimization/newton-optimization", run)

}  // namespace
