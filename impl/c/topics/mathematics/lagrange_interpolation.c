// Lagrange interpolation: the one polynomial of lowest degree through a set of points, built as a sum of basis polynomials.
//
// The basis polynomial L_i is 1 at the i-th point's x and 0 at every other point's x. Scaled by y_i, it
// passes through point i and vanishes at the others, so adding the scaled basis polynomials of all the
// points gives a curve through every one of them.
#include <math.h>
#include <stdbool.h>
#include <string.h>

#include "algoviz/topic.h"

// L_i(x): the product over every other node j of (x − x_j) / (x_i − x_j).
static double basis(const AvReals *xs, int i, double x) {
  double product = 1.0;
  for (int j = 0; j < xs->len; j++) {
    if (j != i) {
      product *= (x - xs->items[j]) / (xs->items[i] - xs->items[j]);
    }
  }
  return product;
}

// Return the interpolating polynomial at each sample x, drawing it as the terms y_i · L_i are added.
static double *interpolate(const AvReals *xs, const AvReals *ys, const AvReals *samples, AvPlane *plane,
                           const AvInts *nodes) {
  double *total = AV_NEW(double, samples->len);
  double *term = AV_NEW(double, 2 * samples->len);
  double *sum = AV_NEW(double, 2 * samples->len);
  for (int i = 0; i < xs->len; i++) {
    av_plane_mark(plane, nodes->items[i], "active");
    for (int k = 0; k < samples->len; k++) {
      const double height = ys->items[i] * basis(xs, i, samples->items[k]);
      term[2 * k] = samples->items[k];
      term[2 * k + 1] = height;
      total[k] += height;
    }
    av_plane_path(plane, "newest term", term, samples->len, false, "frontier");
    for (int k = 0; k < samples->len; k++) {
      sum[2 * k] = samples->items[k];
      sum[2 * k + 1] = total[k];
    }
    av_plane_path(plane, "interpolant", sum, samples->len, false, "path");
    av_plane_mark(plane, nodes->items[i], "done");
  }
  av_plane_path(plane, "newest term", NULL, 0, false, NULL);
  return total;
}

// Runge's function 1 / (1 + 25x²): smooth, yet hard to interpolate at equally spaced points.
static double runge(double x) { return 1.0 / (1.0 + 25.0 * x * x); }

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "frontier", "The newest term");
  av_legend(t, "path", "Interpolant");
  AvPlane *plane = av_plane(t, "plane", av_get(input, "plane"));
  AvReals xs = {0};
  AvReals ys = {0};
  const bool given = av_has(input, "points");
  if (given) {
    const AvJson *points = av_get(input, "points");
    for (int i = 0; i < av_len(points); i++) {
      av_push(&xs, av_at_real(av_at(points, i), 0));
      av_push(&ys, av_at_real(av_at(points, i), 1));
    }
  } else {
    // Samples of Runge's function at n nodes on [-1, 1], equally spaced or at Chebyshev points.
    const int n = (int)av_get_int(input, "nodes");
    for (int k = 0; k < n; k++) {
      double x;
      if (strcmp(av_get_str(input, "spacing"), "chebyshev") == 0) {
        x = -av_cos((2 * k + 1) * AV_PI / (2 * n));  // crowded towards the ends
      } else {
        x = -1.0 + 2.0 * k / (n - 1);
      }
      av_push(&xs, x);
      av_push(&ys, runge(x));
    }
  }
  enum { COUNT = 80 };
  AvReals samples = {0};
  for (int k = 0; k <= COUNT; k++) {
    av_push(&samples, av_plane_x_min(plane) + (av_plane_x_max(plane) - av_plane_x_min(plane)) * k / COUNT);
  }
  if (!given) {
    double *function = AV_NEW(double, 2 * samples.len);
    for (int k = 0; k < samples.len; k++) {
      function[2 * k] = samples.items[k];
      function[2 * k + 1] = runge(samples.items[k]);
    }
    av_plane_path(plane, "Runge's function", function, samples.len, false, NULL);
  }
  AvInts nodes = {0};
  for (int i = 0; i < xs.len; i++) {
    const int node = av_plane_add_labelled(plane, xs.items[i], ys.items[i], av_format("P%d", i), "dot");
    av_push(&nodes, node);
  }
  const double *curve = interpolate(&xs, &ys, &samples, plane, &nodes);
  av_set(t, "degree", av_int(xs.len - 1));
  if (!given) {
    double worst = 0.0;  // how far the interpolant strays from the function between -1 and 1
    for (int k = 0; k < samples.len; k++) {
      if (-1.0 <= samples.items[k] && samples.items[k] <= 1.0) {
        const double error = fabs(curve[k] - runge(samples.items[k]));
        if (worst < error) {
          worst = error;
        }
      }
    }
    av_set(t, "largest error", av_real(worst));
  }
}

ALGOVIZ_TOPIC("mathematics/lagrange-interpolation", run);
