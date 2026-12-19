// Bisection method: trap a root between two points where the function has opposite signs, then halve the gap.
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

// Whether two nonzero numbers are both negative or both positive. Comparing signs, unlike p * q > 0, cannot underflow.
static bool same_sign(double p, double q) { return (p < 0.0) == (q < 0.0); }

// Put an x within tolerance of a root in [a, b] in *root and return true, or return false if f(a) and f(b)
// have the same sign.
static bool bisect(const double *coefficients, int n, double a, double b, double tolerance, int max_steps,
                   AvPlane *plane, AvPlot *chart, AvTracer *t, double *root) {
  double fa = value(coefficients, n, a);
  double fb = value(coefficients, n, b);
  const int left = av_plane_add_labelled(plane, a, fa, "a", "dot");
  const int right = av_plane_add_labelled(plane, b, fb, "b", "dot");
  av_plane_path(plane, "bracket", ((double[]){a, 0.0, b, 0.0}), 2, false, "frontier");
  if (fa == 0.0) {
    av_plane_mark(plane, left, "path");
    *root = a;
    return true;
  }
  if (fb == 0.0) {
    av_plane_mark(plane, right, "path");
    *root = b;
    return true;
  }
  if (same_sign(fa, fb)) {
    av_plane_mark_all(plane, ((int[]){left, right}), 2, "rejected");
    av_note(t, "f(a) and f(b) have the same sign, so nothing says a root lies between them: bisection cannot start");
    return false;
  }

  int middle = -1;
  for (int step = 1; step <= max_steps; step++) {
    const double m = a + (b - a) / 2;
    const double fm = value(coefficients, n, m);
    if (middle < 0) {
      middle = av_plane_add_labelled(plane, m, fm, "m", "diamond");
    } else {
      av_plane_move(plane, middle, m, fm);
    }
    av_plane_probe(plane, middle);
    const double error = (b - a) / 2;  // the root lies in [a, b], so it is at most this far from m
    av_plot_add(chart, "error bound", step, av_log(error) / av_log(10.0));
    av_set(t, "m", av_real(m));
    av_set(t, "f(m)", av_real(fm));
    av_set(t, "error bound", av_real(error));
    if (fm == 0.0 || error <= tolerance) {
      av_plane_mark(plane, middle, "path");
      *root = m;
      return true;
    }
    // The sign test: the root is in whichever half still has a change of sign.
    if (same_sign(fa, fm)) {
      av_plane_path(plane, "dropped half", ((double[]){a, 0.0, m, 0.0}), 2, false, "rejected");
      a = m;
      fa = fm;
      av_plane_move(plane, left, a, fa);
    } else {
      av_plane_path(plane, "dropped half", ((double[]){m, 0.0, b, 0.0}), 2, false, "rejected");
      b = m;
      fb = fm;
      av_plane_move(plane, right, b, fb);
    }
    av_plane_path(plane, "bracket", ((double[]){a, 0.0, b, 0.0}), 2, false, "frontier");
  }
  av_notef(t, "Out of steps after %d halvings: the root is somewhere in the bracket", max_steps);
  *root = a + (b - a) / 2;
  return true;
}

static void run(const AvJson *input, AvTracer *t) {
  const AvJson *cs = av_get(input, "coefficients");
  const int n = av_len(cs);
  const double *coefficients = av_as_reals(cs);
  av_legend(t, "frontier", "Bracket");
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
  AvPlot *chart = av_plot(t, "error", ((const char *[]){"error bound"}), 1, "step", "log10 error bound");
  double root;
  bisect(coefficients, n, av_get_real(input, "a"), av_get_real(input, "b"), av_get_real(input, "tolerance"),
         (int)av_get_int(input, "max_steps"), plane, chart, t, &root);
}

ALGOVIZ_TOPIC("mathematics/bisection-method", run);
