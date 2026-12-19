// Newton's method: find where a curve crosses zero by following its tangent line, again and again.
#include "algoviz/topic.h"

// The polynomial at x, by Horner's rule. coefficients[k] multiplies x to the power k.
static double value(const double *coefficients, int n, double x) {
  double total = 0.0;
  for (int k = n - 1; k >= 0; k--) {
    total = total * x + coefficients[k];
  }
  return total;
}

// The derivative of the polynomial at x: the slope of its tangent line there.
static double slope(const double *coefficients, int n, double x) {
  double total = 0.0;
  for (int k = n - 1; k >= 1; k--) {
    total = total * x + k * coefficients[k];
  }
  return total;
}

// Return true and set *root to an x where the polynomial is within tolerance of zero, or false if the
// method does not get there.
static bool newton(const double *coefficients, int n, double x, double tolerance, int max_steps, AvPlane *plane,
                   AvPlot *chart, AvTracer *t, double *root) {
  for (int step = 0; step <= max_steps; step++) {
    const double y = value(coefficients, n, x);
    const int point = av_plane_add_labelled(plane, x, y, av_format("x%d", step), "dot");
    av_plot_add(chart, "estimate", step, x);
    av_set(t, "x", av_real(x));
    av_set(t, "f(x)", av_real(y));
    if (fabs(y) <= tolerance) {
      av_plane_mark(plane, point, "path");
      *root = x;
      return true;
    }
    if (step == max_steps) {
      break;
    }
    const double m = slope(coefficients, n, x);
    if (m == 0.0) {
      av_note(t, "The tangent here is flat. It never meets the axis, so there is no next estimate.");
      av_plane_mark(plane, point, "rejected");
      return false;
    }
    const double next_x = x - y / m;  // where the tangent line at (x, y) crosses the axis
    av_plane_path(plane, "tangent", ((double[]){x, y, next_x, 0.0}), 2, false, "active");
    x = next_x;
  }
  av_notef(t, "Still not at a root after %d steps: give up", max_steps);
  return false;
}

static void run(const AvJson *input, AvTracer *t) {
  const AvJson *list = av_get(input, "coefficients");
  int n = av_len(list);
  const double *coefficients = av_as_reals(list);
  AvPlane *plane = av_plane(t, "curve", av_get(input, "plane"));
  const int samples = 48;
  double *curve = AV_NEW(double, 2 * (samples + 1));
  for (int k = 0; k <= samples; k++) {
    const double x = av_plane_x_min(plane) + (av_plane_x_max(plane) - av_plane_x_min(plane)) * k / samples;
    curve[2 * k] = x;
    curve[2 * k + 1] = value(coefficients, n, x);
  }
  av_plane_path(plane, "curve", curve, samples + 1, false, NULL);
  av_plane_path(plane, "axis", ((double[]){av_plane_x_min(plane), 0.0, av_plane_x_max(plane), 0.0}), 2, false, NULL);
  AvPlot *chart = av_plot(t, "estimates", ((const char *[]){"estimate"}), 1, "step", "x");
  double root;
  newton(coefficients, n, av_get_real(input, "start"), av_get_real(input, "tolerance"),
         (int)av_get_int(input, "max_steps"), plane, chart, t, &root);
}

ALGOVIZ_TOPIC("mathematics/newtons-method", run);
