// Catmull-Rom spline: a smooth curve through every control point, built one segment at a time.
//
// The segment from P[i] to P[i+1] is a cubic that leaves P[i] along a tangent taken from its
// neighbours P[i-1] and P[i+1], and arrives at P[i+1] along a tangent taken from P[i] and P[i+2].
// How far apart the points are counted to be (the knot spacing, |P[i+1] - P[i]| to the power
// alpha) decides how much the curve overshoots: alpha 0 is uniform, 1/2 centripetal, 1 chordal.
#include "algoviz/topic.h"

// The colour of the curve drawn for each alpha in turn.
static const char *const STATES[3] = {"done", "path", "target"};

// The usual names of the three common choices of alpha.
static const char *name_of(double alpha) {
  if (alpha == 0.0) return "uniform";
  if (alpha == 0.5) return "centripetal";
  if (alpha == 1.0) return "chordal";
  return "other";
}

// |b - a| to the power alpha, as exp(alpha * log(|b - a|^2) / 2). Equal points count as 1 apart.
static double knot_gap(double ax, double ay, double bx, double by, double alpha) {
  const double dx = bx - ax;
  const double dy = by - ay;
  const double d2 = dx * dx + dy * dy;
  if (d2 == 0.0) return 1.0;
  return av_exp(alpha * av_log(d2) / 2.0);
}

// The tangent at point i, scaled to a segment whose knot gap is `span`. It blends the chord into i
// and the chord out of i, each divided by its knot gap. With equal gaps it is (P[i+1] - P[i-1]) / 2.
static void tangent(const double *xs, const double *ys, const double *gaps, int k, double span, double *out_x,
                    double *out_y) {
  const double g0 = gaps[k - 1];  // from i-1 to i
  const double g1 = gaps[k];      // from i to i+1
  const double tx = (xs[k] - xs[k - 1]) / g0 - (xs[k + 1] - xs[k - 1]) / (g0 + g1) + (xs[k + 1] - xs[k]) / g1;
  const double ty = (ys[k] - ys[k - 1]) / g0 - (ys[k + 1] - ys[k - 1]) / (g0 + g1) + (ys[k + 1] - ys[k]) / g1;
  *out_x = tx * span;  // per unit of the segment's own parameter, which runs from 0 to 1
  *out_y = ty * span;
}

// The cubic that starts at p with slope m and ends at q with slope n, at s between 0 and 1.
static double hermite(double p, double m, double q, double n, double s) {
  const double s2 = s * s;
  const double s3 = s2 * s;
  return (2.0 * s3 - 3.0 * s2 + 1.0) * p + (s3 - 2.0 * s2 + s) * m + (-2.0 * s3 + 3.0 * s2) * q + (s3 - s2) * n;
}

// The control points steering segment `seg`: its two ends and their outer neighbours.
static AvInts neighbourhood(const int *control, int n, int seg) {
  AvInts points = {0};
  const int lo = seg - 1 > 0 ? seg - 1 : 0;
  const int hi = seg + 3 < n ? seg + 3 : n;
  for (int k = lo; k < hi; k++) av_push(&points, control[k]);
  return points;
}

// Draw the spline through the control points, `steps` pieces per segment.
static void catmull_rom(AvPlane *plane, AvTracer *t, const int *control, int n, double alpha, int steps,
                        const char *curve, const char *state) {
  // One extra point at each end, the mirror image of the second point, so every segment has four.
  const int m = n + 2;
  double *xs = AV_NEW(double, m);
  double *ys = AV_NEW(double, m);
  xs[0] = 2.0 * av_plane_x(plane, control[0]) - av_plane_x(plane, control[1]);
  ys[0] = 2.0 * av_plane_y(plane, control[0]) - av_plane_y(plane, control[1]);
  for (int k = 0; k < n; k++) {
    xs[k + 1] = av_plane_x(plane, control[k]);
    ys[k + 1] = av_plane_y(plane, control[k]);
  }
  xs[n + 1] = 2.0 * av_plane_x(plane, control[n - 1]) - av_plane_x(plane, control[n - 2]);
  ys[n + 1] = 2.0 * av_plane_y(plane, control[n - 1]) - av_plane_y(plane, control[n - 2]);
  double *gaps = AV_NEW(double, m - 1);
  for (int k = 0; k + 1 < m; k++) gaps[k] = knot_gap(xs[k], ys[k], xs[k + 1], ys[k + 1], alpha);

  av_plane_path(plane, curve, ((double[]){xs[1], ys[1]}), 1, false, state);
  for (int seg = 0; seg < n - 1; seg++) {
    const int a = seg + 1;  // the segment runs from xs[a] to xs[a + 1]
    av_set(t, "segment", av_str(av_format("P%d to P%d", seg, seg + 1)));
    AvInts around = neighbourhood(control, n, seg);
    av_plane_mark_all(plane, around.items, around.len, "frontier");
    av_plane_mark_all(plane, ((int[]){control[a - 1], control[a]}), 2, "active");
    double mx, my, nx, ny;
    tangent(xs, ys, gaps, seg + 1, gaps[a], &mx, &my);
    tangent(xs, ys, gaps, seg + 2, gaps[a], &nx, &ny);
    // A third of each tangent, drawn from its end of the segment: the handles of the same curve as a Bezier.
    av_plane_path(plane, "tangents", ((double[]){xs[a] + mx / 3.0, ys[a] + my / 3.0, xs[a], ys[a]}), 2, false, "pivot");
    av_plane_path(plane, "arriving tangent",
                  ((double[]){xs[a + 1], ys[a + 1], xs[a + 1] - nx / 3.0, ys[a + 1] - ny / 3.0}), 2, false, "pivot");
    for (int k = 1; k <= steps; k++) {
      const double s = (double)k / steps;
      const double x = hermite(xs[a], mx, xs[a + 1], nx, s);
      const double y = hermite(ys[a], my, ys[a + 1], ny, s);
      av_plane_extend(plane, curve, x, y);
    }
    AvInts again = neighbourhood(control, n, seg);
    av_plane_mark_all(plane, again.items, again.len, "idle");
  }
  av_plane_path(plane, "tangents", NULL, 0, false, NULL);
  av_plane_path(plane, "arriving tangent", NULL, 0, false, NULL);
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "tree", "Control polygon");
  av_legend(t, "active", "Ends of the segment");
  av_legend(t, "frontier", "Neighbours that set the tangents");
  av_legend(t, "pivot", "Tangent handles");
  AvPlane *plane = av_plane(t, "plane", av_get(input, "plane"));
  const AvJson *points = av_get(input, "points");
  const int n = av_len(points);
  int *control = AV_NEW(int, n);
  for (int k = 0; k < n; k++) {
    const AvJson *point = av_at(points, k);
    control[k] = av_plane_add_labelled(plane, av_at_real(point, 0), av_at_real(point, 1), av_format("P%d", k), "dot");
  }
  double *polygon = AV_NEW(double, 2 * n);
  for (int k = 0; k < n; k++) {
    polygon[2 * k] = av_plane_x(plane, control[k]);
    polygon[2 * k + 1] = av_plane_y(plane, control[k]);
  }
  av_plane_path(plane, "control polygon", polygon, n, false, "tree");
  const AvJson *alphas = av_get(input, "alphas");
  for (int k = 0; k < av_len(alphas); k++) {
    const double alpha = av_at_real(alphas, k);
    const char *state = STATES[k % 3];
    av_legend(t, state, av_format("Curve, %s", name_of(alpha)));
    av_set(t, "alpha", av_real(alpha));
    av_notef(t, "The %s spline", name_of(alpha));
    catmull_rom(plane, t, control, n, alpha, (int)av_get_int(input, "steps"), av_format("%s curve", name_of(alpha)),
                state);
  }
}

ALGOVIZ_TOPIC("geometry/catmull-rom-spline", run);
