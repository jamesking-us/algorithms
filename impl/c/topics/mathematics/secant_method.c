// Secant method: find a root by following the line through the last two estimates to where it crosses zero.
#include <math.h>
#include <stdbool.h>

#include "algoviz/topic.h"

// The polynomial at x, by Horner's rule. coefficients[k] multiplies x to the power k.
static double value(const double *coefficients, int n, double x) {
  double total = 0.0;
  for (int k = n - 1; k >= 0; k--) {
    total = total * x + coefficients[k];
  }
  return total;
}

// log10 |y|, the size of f(x) as a power of ten: -6 means f(x) is about 0.000001. Zero counts as 1e-16.
static double digits(double y) {
  const double size = fabs(y);
  return av_log(size > 1e-16 ? size : 1e-16) / av_log(10.0);
}

// Put an x where the polynomial is within tolerance of zero in *root and return true, or return false if
// the method does not get there.
static bool secant(const double *coefficients, int n, double x0, double x1, double tolerance, int max_steps,
                   AvPlane *plane, AvPlot *chart, AvTracer *t, double *root) {
  double f0 = value(coefficients, n, x0);
  double f1 = value(coefficients, n, x1);
  int older = av_plane_add_labelled(plane, x0, f0, "x0", "dot");
  int newer = av_plane_add_labelled(plane, x1, f1, "x1", "dot");
  av_plot_add(chart, "secant", 1, digits(f0));
  av_plot_add(chart, "secant", 2, digits(f1));
  for (int step = 2; step < max_steps + 2; step++) {
    if (fabs(f1) <= tolerance) {
      av_plane_mark(plane, newer, "path");
      *root = x1;
      return true;
    }
    if (f1 == f0) {
      av_note(t, "The last two points are level: the line through them never meets the axis");
      av_plane_mark_all(plane, ((int[]){older, newer}), 2, "rejected");
      return false;
    }
    const double x2 = x1 - f1 * (x1 - x0) / (f1 - f0);  // where the line through (x0, f0) and (x1, f1) crosses the axis
    if (fabs(x2) > 1e6) {
      av_note(t, "The line through the last two points is nearly level and sends the next estimate far away: give up");
      return false;
    }
    av_plane_path(plane, "secant", ((double[]){x0, f0, x1, f1, x2, 0.0}), 3, false, "active");
    const double f2 = value(coefficients, n, x2);
    av_plane_mark(plane, older, "visited");
    older = newer;
    newer = av_plane_add_labelled(plane, x2, f2, av_format("x%d", step), "dot");
    av_plot_add(chart, "secant", step + 1, digits(f2));
    av_set(t, "x", av_real(x2));
    av_set(t, "f(x)", av_real(f2));
    x0 = x1;
    f0 = f1;
    x1 = x2;
    f1 = f2;
  }
  if (fabs(f1) <= tolerance) {
    av_plane_mark(plane, newer, "path");
    *root = x1;
    return true;
  }
  av_notef(t, "Still not at a root after %d steps: give up", max_steps);
  return false;
}

// Bisection on the same function, for comparison: only how close each midpoint is to a root is drawn.
static bool bisection(const double *coefficients, int n, double a, double b, double tolerance, int max_steps,
                      AvPlot *chart, double *root) {
  double fa = value(coefficients, n, a);
  const double fb = value(coefficients, n, b);
  av_plot_add(chart, "bisection", 1, digits(fa));
  av_plot_add(chart, "bisection", 2, digits(fb));
  for (int step = 1; step <= max_steps; step++) {
    const double m = a + (b - a) / 2;
    const double fm = value(coefficients, n, m);
    av_plot_add(chart, "bisection", step + 2, digits(fm));
    if (fabs(fm) <= tolerance) {
      *root = m;
      return true;
    }
    if ((fa < 0.0) == (fm < 0.0)) {
      a = m;
      fa = fm;
    } else {
      b = m;
    }
  }
  return false;
}

static void run(const AvJson *input, AvTracer *t) {
  const AvJson *cs = av_get(input, "coefficients");
  const int n = av_len(cs);
  const double *coefficients = av_as_reals(cs);
  AvPlane *plane = av_plane(t, "curve", av_get(input, "plane"));
  enum { SAMPLES = 48 };
  double *curve = AV_NEW(double, 2 * (SAMPLES + 1));
  for (int k = 0; k <= SAMPLES; k++) {
    const double x = av_plane_x_min(plane) + (av_plane_x_max(plane) - av_plane_x_min(plane)) * k / SAMPLES;
    curve[2 * k] = x;
    curve[2 * k + 1] = value(coefficients, n, x);
  }
  av_plane_path(plane, "curve", curve, SAMPLES + 1, false, NULL);
  av_plane_path(plane, "axis", ((double[]){av_plane_x_min(plane), 0.0, av_plane_x_max(plane), 0.0}), 2, false, NULL);
  AvPlot *chart =
      av_plot(t, "accuracy", ((const char *[]){"secant", "bisection"}), 2, "evaluations of f", "log10 |f(x)|");
  const double x0 = av_get_real(input, "x0");
  const double x1 = av_get_real(input, "x1");
  const double tolerance = av_get_real(input, "tolerance");
  double root;
  secant(coefficients, n, x0, x1, tolerance, (int)av_get_int(input, "max_steps"), plane, chart, t, &root);
  const double f0 = value(coefficients, n, x0);
  const double f1 = value(coefficients, n, x1);
  if (f0 != 0.0 && f1 != 0.0 && (f0 < 0.0) != (f1 < 0.0)) {
    av_note(t, "For comparison, bisection on the same function, starting from the same two points");
    bisection(coefficients, n, x0, x1, tolerance, (int)av_get_int(input, "bisection_steps"), chart, &root);
  } else {
    av_note(t, "f has the same sign at both starting points, so bisection could not even start from them");
  }
}

ALGOVIZ_TOPIC("mathematics/secant-method", run);
