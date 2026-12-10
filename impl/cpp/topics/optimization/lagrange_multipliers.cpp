// Lagrange multipliers: minimise f(x, y) on the curve g(x, y) = 0 by Newton's method on the Lagrangian.
//
// At a constrained minimum the contour line of f through the point touches the constraint curve,
// so the two gradients are parallel: ∇f = λ·∇g for some number λ, the multiplier. Together with
// g = 0 that is three equations in x, y and λ. They say the Lagrangian L = f − λ·g is flat in all
// three directions, and Newton's method solves them: a 3-by-3 linear system per step.
#include <algorithm>
#include <array>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

constexpr double LN10 = 2.302585092994046;
constexpr int RING = 48;        // corners of the polygons drawn for circles and ellipses
constexpr double ARROW = 0.25;  // gradients are drawn this many times their length

using Positions = std::vector<std::pair<double, double>>;
using Row = std::array<double, 3>;
using Matrix = std::array<Row, 3>;

// f = (x − a)² + stretch·(y − b)², from "objective": [a, b, stretch]: elliptical contour lines round (a, b).
struct Objective {
  double a, b, stretch;
};

// g = curve·(x² + y²) + u·x + v·y − w, from "constraint": [curve, u, v, w]: a circle, or a line if curve is 0.
struct Constraint {
  double curve, u, v, w;
};

// The square root by Newton's iteration, written out so that all four languages get the same digits.
//
// Starting above the root, each step at least halves the distance to it, and 60 steps are plenty
// for the sizes met here. In your own code, call the library's sqrt.
double square_root(double value) {
  if (value <= 0.0) return 0.0;
  double root = (value + 1.0) / 2.0;  // never below the true root
  for (int k = 0; k < 60; k++) root = (root + value / root) / 2.0;
  return root;
}

double f_value(const Objective& o, double x, double y) {
  return (x - o.a) * (x - o.a) + o.stretch * (y - o.b) * (y - o.b);
}

std::pair<double, double> f_gradient(const Objective& o, double x, double y) {
  return {2.0 * (x - o.a), 2.0 * o.stretch * (y - o.b)};
}

double g_value(const Constraint& c, double x, double y) { return c.curve * (x * x + y * y) + c.u * x + c.v * y - c.w; }

std::pair<double, double> g_gradient(const Constraint& c, double x, double y) {
  return {2.0 * c.curve * x + c.u, 2.0 * c.curve * y + c.v};
}

// The determinant of a 3-by-3 matrix, expanded along the first row.
double det3(const Matrix& m) {
  return (m[0][0] * (m[1][1] * m[2][2] - m[1][2] * m[2][1]) - m[0][1] * (m[1][0] * m[2][2] - m[1][2] * m[2][0]) +
          m[0][2] * (m[1][0] * m[2][1] - m[1][1] * m[2][0]));
}

// Solve m·d = rhs by Cramer's rule; nothing if m is singular.
std::optional<Row> solve3(const Matrix& m, const Row& rhs) {
  const double det = det3(m);
  if (det == 0.0) return std::nullopt;
  Row answer{};
  for (std::size_t col = 0; col < 3; col++) {
    Matrix swapped = m;
    for (std::size_t r = 0; r < 3; r++) swapped[r][col] = rhs[r];
    answer[col] = det3(swapped) / det;
  }
  return answer;
}

// Points along g = 0: a circle, or a line long enough to cross the plane.
Positions constraint_curve(const TracedPlane& plane, const Constraint& con, const Positions& ring) {
  Positions out;
  if (con.curve != 0.0) {
    const double cx = -con.u / (2.0 * con.curve);
    const double cy = -con.v / (2.0 * con.curve);
    const double r = square_root(con.w / con.curve + cx * cx + cy * cy);
    for (const auto& [c, s] : ring) out.emplace_back(cx + r * c, cy + r * s);
    return out;
  }
  // u·x + v·y = w: the point nearest the origin, then far along the line both ways.
  const double n2 = con.u * con.u + con.v * con.v;
  const double px = con.u * con.w / n2;
  const double py = con.v * con.w / n2;
  const double reach = (plane.x_max() - plane.x_min() + plane.y_max() - plane.y_min()) / square_root(n2);
  out.emplace_back(px - reach * con.v, py + reach * con.u);
  out.emplace_back(px + reach * con.v, py - reach * con.u);
  return out;
}

// The contour line f = level: an ellipse round (a, b).
Positions level_set(const Objective& o, double level, const Positions& ring) {
  const double rx = square_root(level);
  const double ry = square_root(level / o.stretch);
  Positions out;
  for (const auto& [c, s] : ring) out.emplace_back(o.a + rx * c, o.b + ry * s);
  return out;
}

struct Result {
  double x, y, lam;
};

// Newton's method on ∇L = 0, where L = f − λ·g. Returns x, y and λ.
Result newton_lagrange(TracedPlane& plane, TracedGrid& table, TracedPlot& chart, Tracer& t, const Objective& obj,
                       const Constraint& con, double start_x, double start_y, double tolerance, int max_steps,
                       const Positions& ring) {
  const double curve = con.curve;
  const double stretch = obj.stretch;
  double x = start_x;
  double y = start_y;
  // The first multiplier: the λ that brings λ·∇g closest to ∇f at the start (least squares).
  auto [fx, fy] = f_gradient(obj, x, y);
  auto [gx, gy] = g_gradient(con, x, y);
  const double gg = gx * gx + gy * gy;
  double lam = gg > 0.0 ? (fx * gx + fy * gy) / gg : 0.0;
  const int point = plane.add(x, y, "x");
  plane.path("trail", {{x, y}}, false, "path");
  for (int step = 0; step <= max_steps; step++) {
    const auto [fx1, fy1] = f_gradient(obj, x, y);
    const auto [gx1, gy1] = g_gradient(con, x, y);
    fx = fx1;
    fy = fy1;
    gx = gx1;
    gy = gy1;
    const double g = g_value(con, x, y);
    // ∇L: how far from flat the Lagrangian is. All three parts are zero at a solution.
    const double lx = fx - lam * gx;
    const double ly = fy - lam * gy;
    table.set_real(0, 0, x);
    table.set_real(0, 1, y);
    table.set_real(0, 2, lam);
    table.set_real(1, 0, lx);
    table.set_real(1, 1, ly);
    table.set_real(1, 2, -g);
    plane.path("level set of f", level_set(obj, f_value(obj, x, y), ring), true, "frontier");
    plane.path("∇f", {{x, y}, {x + ARROW * fx, y + ARROW * fy}}, false, "active");
    plane.path("λ·∇g", {{x, y}, {x + ARROW * lam * gx, y + ARROW * lam * gy}}, false, "pivot");
    t.set("∇f × ∇g", fx * gy - fy * gx);
    const double residual = lx * lx + ly * ly + g * g;
    chart.add("residual", step, fmath::log(std::max(residual, 1e-32)) / (2.0 * LN10));
    if (residual < tolerance * tolerance) {
      t.set("steps", step);
      // Second-order check: is f curving up or down along the constraint? Walk along its tangent.
      const double tx = -gy;
      const double ty = gx;
      const double bend = 2.0 * (1.0 - lam * curve) * tx * tx + 2.0 * (stretch - lam * curve) * ty * ty;
      if (bend > 0) {
        plane.mark(point, "done");
        t.note("∇f = λ·∇g and g = 0, and f curves up along the constraint: a constrained minimum");
      } else {
        plane.mark(point, "rejected");
        t.note("∇f = λ·∇g and g = 0, but f curves down along the constraint: this is not a minimum");
      }
      return {x, y, lam};
    }
    if (step == max_steps) break;
    t.set("step", step + 1);
    // The Jacobian of (Lx, Ly, −g) with respect to (x, y, λ).
    const Matrix jacobian{Row{2.0 - lam * 2.0 * curve, 0.0, -gx}, Row{0.0, 2.0 * stretch - lam * 2.0 * curve, -gy},
                          Row{-gx, -gy, 0.0}};
    const std::optional<Row> d = solve3(jacobian, Row{-lx, -ly, g});
    if (!d) {
      t.note("The Newton system is singular here: stop");
      return {x, y, lam};
    }
    x = x + (*d)[0];
    y = y + (*d)[1];
    lam = lam + (*d)[2];
    if (!(plane.x_min() <= x && x <= plane.x_max() && plane.y_min() <= y && y <= plane.y_max())) {
      t.note("Newton's step has left the map: this start is too far from a solution");
      return {x, y, lam};
    }
    plane.move(point, x, y);
    plane.extend("trail", x, y);
  }
  t.note("Reached the steps limit, " + std::to_string(max_steps));
  return {x, y, lam};
}

void run(const Json& input, Tracer& t) {
  const Json& o = input["objective"];
  const Json& c = input["constraint"];
  const Objective obj{o[0].as_double(), o[1].as_double(), o[2].as_double()};
  const Constraint con{c[0].as_double(), c[1].as_double(), c[2].as_double(), c[3].as_double()};
  TracedPlane plane = t.plane("landscape", input["plane"]);
  plane.set_field(41, 41, [&](double x, double y) { return f_value(obj, x, y); });
  Positions ring;
  for (int k = 0; k < RING; k++) {
    ring.emplace_back(fmath::cos(2.0 * fmath::PI * k / RING), fmath::sin(2.0 * fmath::PI * k / RING));
  }
  t.legend("tree", "Constraint g = 0");
  t.legend("frontier", "Contour line of f");
  t.legend("active", "∇f");
  t.legend("pivot", "λ·∇g");
  t.legend("done", "Constrained minimum");
  t.legend("rejected", "Not a minimum");
  plane.path("g = 0", constraint_curve(plane, con, ring), con.curve != 0.0, "tree");
  const int centre = plane.add(obj.a, obj.b, "lowest f", "diamond");
  plane.mark(centre, "target");
  TracedGrid table = t.table("Newton on the Lagrangian", {"x, y, λ", "∇L"}, {"x", "y", "λ"});
  TracedPlot chart = t.plot("residual", {"residual"}, "step", "log₁₀ of |∇L|");
  newton_lagrange(plane, table, chart, t, obj, con, input["start"][0].as_double(), input["start"][1].as_double(),
                  input["tolerance"].as_double(), static_cast<int>(input["max_steps"].as_int()), ring);
}

ALGOVIZ_TOPIC("optimization/lagrange-multipliers", run)

}  // namespace
