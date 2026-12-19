// Trapezoid and Simpson's rules: estimate the area under a curve from its values at equally spaced points.
//
// The trapezoid rule joins neighbouring points with straight lines. Simpson's rule puts a parabola through
// each pair of panels. Halving the panels keeps every point already used, so only the new midpoints cost
// an evaluation.
#include <math.h>
#include <string.h>

#include "algoviz/topic.h"

// A line through a few positions, as x0, y0, x1, y1, ...; its length is len / 2 positions.
typedef AvReals Line;

static void add_position(Line *line, double x, double y) {
  av_push(line, x);
  av_push(line, y);
}

// sin x, or a polynomial whose coefficients[k] multiplies x to the power k.
typedef struct {
  const char *kind;
  const double *coefficients;
  int n;
} Function;

static double function_at(const Function *f, double x) {
  if (strcmp(f->kind, "sine") == 0) {
    return av_sin(x);
  }
  double total = 0.0;
  for (int k = f->n - 1; k >= 0; k--) {
    total = total * x + f->coefficients[k];
  }
  return total;
}

static double antiderivative(const Function *f, double x) {
  double total = 0.0;
  for (int k = f->n - 1; k >= 0; k--) {
    total = total * x + f->coefficients[k] / (k + 1);
  }
  return total * x;
}

// The area from a to b worked out on paper: from the antiderivative, -cos x or the polynomial's.
static double exact_integral(const Function *f, double a, double b) {
  if (strcmp(f->kind, "sine") == 0) {
    return av_cos(a) - av_cos(b);
  }
  return antiderivative(f, b) - antiderivative(f, a);
}

// h times (half the first value, every value in between, half the last).
static double trapezoid(const AvReals *ys, double h) {
  double total = (ys->items[0] + ys->items[ys->len - 1]) / 2;
  for (int i = 1; i + 1 < ys->len; i++) {
    total += ys->items[i];
  }
  return total * h;
}

// h/3 times the values weighted 1, 4, 2, 4, ..., 2, 4, 1. Needs an even number of panels.
static double simpson(const AvReals *ys, double h) {
  double total = ys->items[0] + ys->items[ys->len - 1];
  for (int i = 1; i + 1 < ys->len; i++) {
    total += (i % 2 == 1 ? 4.0 : 2.0) * ys->items[i];
  }
  return total * h / 3;
}

// log10 of the error, so that each step down the chart is one more correct digit. Zero counts as 1e-16.
static double log_error(double estimate, double exact) {
  const double error = fabs(estimate - exact);
  return av_log(error > 1e-16 ? error : 1e-16) / av_log(10.0);
}

// The panels as one closed line: up each side, along each straight top, and back along the axis.
static Line trapezoid_outline(const AvReals *xs, const AvReals *ys) {
  Line outline = {0};
  add_position(&outline, xs->items[0], 0.0);
  add_position(&outline, xs->items[0], ys->items[0]);
  for (int i = 1; i < xs->len; i++) {
    add_position(&outline, xs->items[i], ys->items[i]);
    add_position(&outline, xs->items[i], 0.0);
    if (i < xs->len - 1) {
      add_position(&outline, xs->items[i], ys->items[i]);
    }
  }
  return outline;
}

// Each pair of panels topped by the parabola through its three points, drawn as eight short pieces.
static Line simpson_outline(const AvReals *xs, const AvReals *ys, double h) {
  Line outline = {0};
  add_position(&outline, xs->items[0], 0.0);
  add_position(&outline, xs->items[0], ys->items[0]);
  for (int i = 0; i + 2 < xs->len; i += 2) {
    const double y0 = ys->items[i];
    const double y1 = ys->items[i + 1];
    const double y2 = ys->items[i + 2];
    for (int k = 1; k <= 8; k++) {
      const double s = k / 4.0;  // how far along the pair, in panels: 0 at its left end, 2 at its right
      const double y = y0 * (s - 1) * (s - 2) / 2 - y1 * s * (s - 2) + y2 * s * (s - 1) / 2;
      add_position(&outline, xs->items[i] + s * h, y);
    }
    add_position(&outline, xs->items[i + 2], 0.0);
    if (i + 2 < xs->len - 1) {
      add_position(&outline, xs->items[i + 2], ys->items[i + 2]);
    }
  }
  return outline;
}

// Return the trapezoid and Simpson estimates with max_panels panels, after showing every halving on the way.
static void integrate(const Function *f, double a, double b, int max_panels, AvPlane *plane, AvGrid *table,
                      AvPlot *chart, AvTracer *t, double estimates[2]) {
  const double exact = exact_integral(f, a, b);
  av_set(t, "exact area", av_real(exact));
  AvReals xs = {0};
  av_push(&xs, a);
  av_push(&xs, b);
  AvReals ys = {0};
  const double fa = function_at(f, a);
  const double fb = function_at(f, b);
  av_push(&ys, fa);
  av_push(&ys, fb);
  av_plane_add(plane, a, ys.items[0]);
  av_plane_add(plane, b, ys.items[1]);
  int panels = 1;
  int column = 0;
  estimates[0] = 0.0;
  estimates[1] = 0.0;
  while (panels < max_panels) {
    panels *= 2;
    const double h = (b - a) / panels;
    // Keep the old points and evaluate f only at the midpoints between them.
    AvReals new_xs = {0};
    av_push(&new_xs, a);
    AvReals new_ys = {0};
    av_push(&new_ys, ys.items[0]);
    for (int i = 1; i <= panels; i++) {
      if (i % 2 == 0) {
        av_push(&new_xs, xs.items[i / 2]);
        av_push(&new_ys, ys.items[i / 2]);
      } else {
        const double x = a + i * h;
        const double y = function_at(f, x);
        const int point = av_plane_add(plane, x, y);
        av_plane_probe(plane, point);
        av_push(&new_xs, x);
        av_push(&new_ys, y);
      }
    }
    xs = new_xs;
    ys = new_ys;
    av_set(t, "panels", av_int(panels));
    av_set(t, "evaluations of f", av_int(panels + 1));
    const double by_trapezoid = trapezoid(&ys, h);
    av_plane_path(plane, "parabolas", NULL, 0, false, NULL);
    const Line trapezoids = trapezoid_outline(&xs, &ys);
    av_plane_path(plane, "trapezoids", trapezoids.items, trapezoids.len / 2, true, "frontier");
    av_grid_set_real(table, 0, column, by_trapezoid);
    av_grid_set_real(table, 1, column, fabs(by_trapezoid - exact));
    av_plot_add(chart, "trapezoid", panels, log_error(by_trapezoid, exact));
    const double by_simpson = simpson(&ys, h);
    const Line parabolas = simpson_outline(&xs, &ys, h);
    av_plane_path(plane, "parabolas", parabolas.items, parabolas.len / 2, true, "path");
    av_grid_set_real(table, 2, column, by_simpson);
    av_grid_set_real(table, 3, column, fabs(by_simpson - exact));
    av_plot_add(chart, "Simpson", panels, log_error(by_simpson, exact));
    estimates[0] = by_trapezoid;
    estimates[1] = by_simpson;
    column++;
  }
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "frontier", "Trapezoids");
  av_legend(t, "path", "Simpson's parabolas");
  Function f = {av_get_str(input, "function"), NULL, 0};
  if (av_has(input, "coefficients")) {
    f.coefficients = av_as_reals(av_get(input, "coefficients"));
    f.n = av_len(av_get(input, "coefficients"));
  }
  const double a = av_get_real(input, "a");
  const double b = av_get_real(input, "b");
  const int max_panels = (int)av_get_int(input, "max_panels");
  AvPlane *plane = av_plane(t, "curve", av_get(input, "plane"));
  enum { SAMPLES = 64 };
  Line curve = {0};
  for (int k = 0; k <= SAMPLES; k++) {
    const double x = av_plane_x_min(plane) + (av_plane_x_max(plane) - av_plane_x_min(plane)) * k / SAMPLES;
    add_position(&curve, x, function_at(&f, x));
  }
  av_plane_path(plane, "curve", curve.items, curve.len / 2, false, NULL);
  av_plane_path(plane, "axis", ((double[]){av_plane_x_min(plane), 0.0, av_plane_x_max(plane), 0.0}), 2, false, NULL);
  AvStrs columns = {0};
  for (int panels = 2; panels <= max_panels; panels *= 2) {
    av_push(&columns, av_format("%d", panels));
  }
  AvGrid *table = av_table(t, "estimates", ((const char *[]){"trapezoid", "trapezoid error", "Simpson", "Simpson error"}),
                           4, columns.items, columns.len);
  AvPlot *chart = av_plot(t, "errors", ((const char *[]){"trapezoid", "Simpson"}), 2, "panels", "log10 error");
  double estimates[2];
  integrate(&f, a, b, max_panels, plane, table, chart, t, estimates);
}

ALGOVIZ_TOPIC("mathematics/numerical-integration", run);
