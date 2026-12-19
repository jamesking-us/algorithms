// Lagrange multipliers: minimise f(x, y) on the curve g(x, y) = 0 by Newton's method on the Lagrangian.
//
// At a constrained minimum the contour line of f through the point touches the constraint curve,
// so the two gradients are parallel: ∇f = λ·∇g for some number λ, the multiplier. Together with
// g = 0 that is three equations in x, y and λ. They say the Lagrangian L = f − λ·g is flat in all
// three directions, and Newton's method solves them: a 3-by-3 linear system per step.
#include "algoviz/topic.h"

#define LN10 2.302585092994046
enum { RING = 48 };  // corners of the polygons drawn for circles and ellipses
#define ARROW 0.25   // gradients are drawn this many times their length

typedef struct {
  double m[3][3];
} Matrix;

// f = (x − a)² + stretch·(y − b)², from "objective": [a, b, stretch]: elliptical contour lines round (a, b).
typedef struct {
  double a, b, stretch;
} Objective;

// g = curve·(x² + y²) + u·x + v·y − w, from "constraint": [curve, u, v, w]: a circle, or a line if curve is 0.
typedef struct {
  double curve, u, v, w;
} Constraint;

// The square root by Newton's iteration, written out so that all four languages get the same digits.
//
// Starting above the root, each step at least halves the distance to it, and 60 steps are plenty
// for the sizes met here. In your own code, call the library's sqrt.
static double square_root(double value) {
  if (value <= 0.0) return 0.0;
  double root = (value + 1.0) / 2.0;  // never below the true root
  for (int k = 0; k < 60; k++) root = (root + value / root) / 2.0;
  return root;
}

static double f_value(const Objective *o, double x, double y) {
  return (x - o->a) * (x - o->a) + o->stretch * (y - o->b) * (y - o->b);
}

static double f_field(void *context, double x, double y) { return f_value(context, x, y); }

static void f_gradient(const Objective *o, double x, double y, double *fx, double *fy) {
  *fx = 2.0 * (x - o->a);
  *fy = 2.0 * o->stretch * (y - o->b);
}

static double g_value(const Constraint *c, double x, double y) {
  return c->curve * (x * x + y * y) + c->u * x + c->v * y - c->w;
}

static void g_gradient(const Constraint *c, double x, double y, double *gx, double *gy) {
  *gx = 2.0 * c->curve * x + c->u;
  *gy = 2.0 * c->curve * y + c->v;
}

// The determinant of a 3-by-3 matrix, expanded along the first row.
static double det3(const Matrix *mat) {
  const double(*m)[3] = mat->m;
  return (m[0][0] * (m[1][1] * m[2][2] - m[1][2] * m[2][1]) - m[0][1] * (m[1][0] * m[2][2] - m[1][2] * m[2][0]) +
          m[0][2] * (m[1][0] * m[2][1] - m[1][1] * m[2][0]));
}

// Solve m·d = rhs by Cramer's rule; false if m is singular.
static bool solve3(const Matrix *m, const double rhs[3], double answer[3]) {
  const double det = det3(m);
  if (det == 0.0) return false;
  for (int col = 0; col < 3; col++) {
    Matrix swapped = *m;
    for (int r = 0; r < 3; r++) swapped.m[r][col] = rhs[r];
    answer[col] = det3(&swapped) / det;
  }
  return true;
}

// Points along g = 0: a circle, or a line long enough to cross the plane. Returns the number of points.
static int constraint_curve(const AvPlane *plane, const Constraint *con, const double *ring, double *out) {
  if (con->curve != 0.0) {
    const double cx = -con->u / (2.0 * con->curve);
    const double cy = -con->v / (2.0 * con->curve);
    const double r = square_root(con->w / con->curve + cx * cx + cy * cy);
    for (int k = 0; k < RING; k++) {
      out[2 * k] = cx + r * ring[2 * k];
      out[2 * k + 1] = cy + r * ring[2 * k + 1];
    }
    return RING;
  }
  // u·x + v·y = w: the point nearest the origin, then far along the line both ways.
  const double n2 = con->u * con->u + con->v * con->v;
  const double px = con->u * con->w / n2;
  const double py = con->v * con->w / n2;
  const double reach = (av_plane_x_max(plane) - av_plane_x_min(plane) + av_plane_y_max(plane) - av_plane_y_min(plane)) /
                       square_root(n2);
  out[0] = px - reach * con->v;
  out[1] = py + reach * con->u;
  out[2] = px + reach * con->v;
  out[3] = py - reach * con->u;
  return 2;
}

// The contour line f = level: an ellipse round (a, b).
static double *level_set(const Objective *o, double level, const double *ring) {
  const double rx = square_root(level);
  const double ry = square_root(level / o->stretch);
  double *out = AV_NEW(double, 2 * RING);
  for (int k = 0; k < RING; k++) {
    out[2 * k] = o->a + rx * ring[2 * k];
    out[2 * k + 1] = o->b + ry * ring[2 * k + 1];
  }
  return out;
}

// Newton's method on ∇L = 0, where L = f − λ·g.
static void newton_lagrange(AvPlane *plane, AvGrid *table, AvPlot *chart, AvTracer *t, const Objective *obj,
                            const Constraint *con, double start_x, double start_y, double tolerance, int max_steps,
                            const double *ring) {
  const double curve = con->curve;
  const double stretch = obj->stretch;
  double x = start_x;
  double y = start_y;
  // The first multiplier: the λ that brings λ·∇g closest to ∇f at the start (least squares).
  double fx, fy, gx, gy;
  f_gradient(obj, x, y, &fx, &fy);
  g_gradient(con, x, y, &gx, &gy);
  const double gg = gx * gx + gy * gy;
  double lam = gg > 0.0 ? (fx * gx + fy * gy) / gg : 0.0;
  const int point = av_plane_add_labelled(plane, x, y, "x", "dot");
  av_plane_path(plane, "trail", ((double[]){x, y}), 1, false, "path");
  for (int step = 0; step <= max_steps; step++) {
    f_gradient(obj, x, y, &fx, &fy);
    g_gradient(con, x, y, &gx, &gy);
    const double g = g_value(con, x, y);
    // ∇L: how far from flat the Lagrangian is. All three parts are zero at a solution.
    const double lx = fx - lam * gx;
    const double ly = fy - lam * gy;
    av_grid_set_real(table, 0, 0, x);
    av_grid_set_real(table, 0, 1, y);
    av_grid_set_real(table, 0, 2, lam);
    av_grid_set_real(table, 1, 0, lx);
    av_grid_set_real(table, 1, 1, ly);
    av_grid_set_real(table, 1, 2, -g);
    av_plane_path(plane, "level set of f", level_set(obj, f_value(obj, x, y), ring), RING, true, "frontier");
    av_plane_path(plane, "∇f", ((double[]){x, y, x + ARROW * fx, y + ARROW * fy}), 2, false, "active");
    av_plane_path(plane, "λ·∇g", ((double[]){x, y, x + ARROW * lam * gx, y + ARROW * lam * gy}), 2, false, "pivot");
    av_set(t, "∇f × ∇g", av_real(fx * gy - fy * gx));
    const double residual = lx * lx + ly * ly + g * g;
    av_plot_add(chart, "residual", step, av_log(residual < 1e-32 ? 1e-32 : residual) / (2.0 * LN10));
    if (residual < tolerance * tolerance) {
      av_set(t, "steps", av_int(step));
      // Second-order check: is f curving up or down along the constraint? Walk along its tangent.
      const double tx = -gy;
      const double ty = gx;
      const double bend = 2.0 * (1.0 - lam * curve) * tx * tx + 2.0 * (stretch - lam * curve) * ty * ty;
      if (bend > 0) {
        av_plane_mark(plane, point, "done");
        av_note(t, "∇f = λ·∇g and g = 0, and f curves up along the constraint: a constrained minimum");
      } else {
        av_plane_mark(plane, point, "rejected");
        av_note(t, "∇f = λ·∇g and g = 0, but f curves down along the constraint: this is not a minimum");
      }
      return;
    }
    if (step == max_steps) break;
    av_set(t, "step", av_int(step + 1));
    // The Jacobian of (Lx, Ly, −g) with respect to (x, y, λ).
    const Matrix jacobian = {{{2.0 - lam * 2.0 * curve, 0.0, -gx},
                              {0.0, 2.0 * stretch - lam * 2.0 * curve, -gy},
                              {-gx, -gy, 0.0}}};
    double d[3];
    if (!solve3(&jacobian, (double[]){-lx, -ly, g}, d)) {
      av_note(t, "The Newton system is singular here: stop");
      return;
    }
    x = x + d[0];
    y = y + d[1];
    lam = lam + d[2];
    if (!(av_plane_x_min(plane) <= x && x <= av_plane_x_max(plane) && av_plane_y_min(plane) <= y &&
          y <= av_plane_y_max(plane))) {
      av_note(t, "Newton's step has left the map: this start is too far from a solution");
      return;
    }
    av_plane_move(plane, point, x, y);
    av_plane_extend(plane, "trail", x, y);
  }
  av_notef(t, "Reached the steps limit, %d", max_steps);
}

static void run(const AvJson *input, AvTracer *t) {
  const AvJson *o = av_get(input, "objective");
  const AvJson *c = av_get(input, "constraint");
  const Objective obj = {av_at_real(o, 0), av_at_real(o, 1), av_at_real(o, 2)};
  const Constraint con = {av_at_real(c, 0), av_at_real(c, 1), av_at_real(c, 2), av_at_real(c, 3)};
  AvPlane *plane = av_plane(t, "landscape", av_get(input, "plane"));
  av_plane_field(plane, 41, 41, f_field, (void *)&obj, false);
  double ring[2 * RING];
  for (int k = 0; k < RING; k++) {
    ring[2 * k] = av_cos(2.0 * AV_PI * k / RING);
    ring[2 * k + 1] = av_sin(2.0 * AV_PI * k / RING);
  }
  av_legend(t, "tree", "Constraint g = 0");
  av_legend(t, "frontier", "Contour line of f");
  av_legend(t, "active", "∇f");
  av_legend(t, "pivot", "λ·∇g");
  av_legend(t, "done", "Constrained minimum");
  av_legend(t, "rejected", "Not a minimum");
  double curve[2 * RING];
  const int count = constraint_curve(plane, &con, ring, curve);
  av_plane_path(plane, "g = 0", curve, count, con.curve != 0.0, "tree");
  const int centre = av_plane_add_labelled(plane, obj.a, obj.b, "lowest f", "diamond");
  av_plane_mark(plane, centre, "target");
  const char *rows[] = {"x, y, λ", "∇L"};
  const char *columns[] = {"x", "y", "λ"};
  AvGrid *table = av_table(t, "Newton on the Lagrangian", rows, 2, columns, 3);
  const char *series[] = {"residual"};
  AvPlot *chart = av_plot(t, "residual", series, 1, "step", "log₁₀ of |∇L|");
  newton_lagrange(plane, table, chart, t, &obj, &con, av_at_real(av_get(input, "start"), 0),
                  av_at_real(av_get(input, "start"), 1), av_get_real(input, "tolerance"),
                  (int)av_get_int(input, "max_steps"), ring);
}

ALGOVIZ_TOPIC("optimization/lagrange-multipliers", run);
