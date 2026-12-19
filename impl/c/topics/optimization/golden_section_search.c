// Golden-section search: shrink a bracket around the minimum of a one-dimensional function, one new evaluation per step.
#include "algoviz/topic.h"

// 1/φ, where φ = (1 + √5) / 2 is the golden ratio. It is the one share of the bracket for
// which the interior point that survives a step sits exactly where the next step needs it.
#define INV_PHI 0.6180339887498949

// The polynomial c0 + c1·x + c2·x² + ..., evaluated from the highest power down (Horner's rule).
static double value(const double *coefficients, int n, double x) {
  double total = 0.0;
  for (int k = n - 1; k >= 0; k--) total = total * x + coefficients[k];
  return total;
}

// Shrink [a, b] until it is narrower than the tolerance. Return its midpoint.
static double golden_section_search(AvPlane *plane, AvPlot *chart, AvTracer *t, const double *coefficients, int n,
                                    double a, double b, double tolerance, int max_steps) {
  const double baseline = av_plane_y_min(plane);
  const int left = av_plane_add_labelled(plane, a, baseline, "a", "diamond");
  const int right = av_plane_add_labelled(plane, b, baseline, "b", "diamond");
  av_plane_path(plane, "bracket", ((double[]){a, baseline, b, baseline}), 2, false, "frontier");
  // Two interior points, each the golden share of the bracket in from one end.
  double c = b - INV_PHI * (b - a);
  double d = a + INV_PHI * (b - a);
  double fc = value(coefficients, n, c);
  double fd = value(coefficients, n, d);
  const int inner_c = av_plane_add_labelled(plane, c, fc, "c", "dot");
  av_plane_probe(plane, inner_c);
  const int inner_d = av_plane_add_labelled(plane, d, fd, "d", "dot");
  av_plane_probe(plane, inner_d);
  int evaluations = 2;
  av_set(t, "evaluations", av_int(evaluations));
  av_plot_add(chart, "width", 0, b - a);

  for (int step = 1; step <= max_steps; step++) {
    if (b - a < tolerance) break;
    av_set(t, "step", av_int(step));
    av_plane_pair(plane, inner_c, inner_d);
    if (fc < fd) {
      // The minimum cannot lie right of d: d becomes the new right end, c the new d.
      b = d;
      av_plane_move(plane, right, b, baseline);
      d = c;
      fd = fc;
      av_plane_move(plane, inner_d, d, fd);
      c = b - INV_PHI * (b - a);
      fc = value(coefficients, n, c);
      av_plane_move(plane, inner_c, c, fc);
      av_plane_probe(plane, inner_c);
    } else {
      // The minimum cannot lie left of c: c becomes the new left end, d the new c.
      a = c;
      av_plane_move(plane, left, a, baseline);
      c = d;
      fc = fd;
      av_plane_move(plane, inner_c, c, fc);
      d = a + INV_PHI * (b - a);
      fd = value(coefficients, n, d);
      av_plane_move(plane, inner_d, d, fd);
      av_plane_probe(plane, inner_d);
    }
    evaluations++;
    av_set(t, "evaluations", av_int(evaluations));
    av_plane_path(plane, "bracket", ((double[]){a, baseline, b, baseline}), 2, false, "frontier");
    av_plot_add(chart, "width", step, b - a);
  }

  if (b - a >= tolerance) av_notef(t, "Reached the steps limit, %d", max_steps);
  const double middle = (a + b) / 2.0;
  const int answer = av_plane_add_labelled(plane, middle, value(coefficients, n, middle), "minimum", "diamond");
  av_plane_mark(plane, answer, "path");
  av_set(t, "minimum at", av_real(middle));
  return middle;
}

static void run(const AvJson *input, AvTracer *t) {
  const AvJson *given = av_get(input, "coefficients");
  const int n = av_len(given);
  const double *coefficients = av_as_reals(given);
  AvPlane *plane = av_plane(t, "function", av_get(input, "plane"));
  const double a = av_at_real(av_get(input, "bracket"), 0);
  const double b = av_at_real(av_get(input, "bracket"), 1);
  // The curve itself, for the reader. The search sees only the values it asks for.
  enum { SAMPLES = 48 };
  double curve[2 * (SAMPLES + 1)];
  for (int k = 0; k <= SAMPLES; k++) {
    const double x = a + (b - a) * k / SAMPLES;
    curve[2 * k] = x;
    curve[2 * k + 1] = value(coefficients, n, x);
  }
  av_plane_path(plane, "f(x)", curve, SAMPLES + 1, false, NULL);
  const char *series[] = {"width"};
  AvPlot *chart = av_plot(t, "bracket", series, 1, "step", "width of the bracket");
  golden_section_search(plane, chart, t, coefficients, n, a, b, av_get_real(input, "tolerance"),
                        (int)av_get_int(input, "max_steps"));
}

ALGOVIZ_TOPIC("optimization/golden-section-search", run);
