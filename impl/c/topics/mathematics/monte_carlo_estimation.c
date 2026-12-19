// Monte Carlo estimation: estimate pi by throwing random points at a square and counting how many land inside a quarter circle.
#include "algoviz/topic.h"

// Points along the arc of radius 1 from (1, 0) to (0, 1), for drawing it, as x0, y0, x1, y1, ...
static double *quarter_circle(int segments) {
  double *arc = AV_NEW(double, 2 * (segments + 1));
  for (int k = 0; k <= segments; k++) {
    const double angle = AV_PI / 2 * k / segments;
    arc[2 * k] = av_cos(angle);
    arc[2 * k + 1] = av_sin(angle);
  }
  return arc;
}

// Return an estimate of pi from `count` random points in the unit square.
// The quarter circle covers pi/4 of the square, so that is the share of points expected inside it.
static double estimate_pi(AvPlane *plane, AvPlot *chart, AvTracer *t, int count, AvPrng *prng) {
  int inside = 0;
  double estimate = 0.0;
  for (int thrown = 1; thrown <= count; thrown++) {
    const double x = av_prng_next_double(prng);
    const double y = av_prng_next_double(prng);
    const int point = av_plane_add(plane, x, y);
    if (x * x + y * y <= 1.0) {
      inside++;
      av_plane_group(plane, point, 0);
    } else {
      av_plane_group(plane, point, 1);
    }
    estimate = 4.0 * inside / thrown;
    av_plot_add(chart, "estimate", thrown, estimate);
  }
  av_set(t, "points", av_int(count));
  av_set(t, "inside", av_int(inside));
  av_set(t, "estimate", av_real(estimate));
  return estimate;
}

static void run(const AvJson *input, AvTracer *t) {
  const int points = (int)av_get_int(input, "points");
  AvPlane *plane = av_plane(t, "square", av_get(input, "plane"));
  av_plane_path(plane, "quarter circle", quarter_circle(32), 33, false, NULL);
  AvPlot *chart = av_plot(t, "running estimate", ((const char *[]){"estimate", "pi"}), 2, "points", "estimate");
  av_plot_add(chart, "pi", 0, AV_PI);  // the true value, drawn as a level line to compare against
  av_plot_add(chart, "pi", points, AV_PI);
  AvPrng prng = av_prng((uint64_t)av_get_int(input, "seed"));
  estimate_pi(plane, chart, t, points, &prng);
}

ALGOVIZ_TOPIC("mathematics/monte-carlo-estimation", run);
