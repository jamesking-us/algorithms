// Gradient descent: walk downhill, each step in proportion to the slope, until the ground is flat.
#include <math.h>

#include "algoviz/topic.h"

// A bowl: its lowest point (cx, cy) and how steeply it rises along x (a) and along y (b).
typedef struct {
  double cx, cy, a, b;
} Bowl;

// The function to minimise: zero at the bowl's centre and rising in every direction. Lower is better.
static double value(const Bowl *bowl, double x, double y) {
  const double dx = x - bowl->cx;
  const double dy = y - bowl->cy;
  return bowl->a * dx * dx + bowl->b * dy * dy;
}

// The bowl as a field over the plane.
static double field(void *context, double x, double y) { return value(context, x, y); }

// The slope at a position: how fast the value rises along x and along y. It points uphill.
static void gradient(const Bowl *bowl, double x, double y, double *gx, double *gy) {
  *gx = 2.0 * bowl->a * (x - bowl->cx);
  *gy = 2.0 * bowl->b * (y - bowl->cy);
}

// Step downhill from the start until the slope is below the tolerance or the steps run out.
static void gradient_descent(AvPlane *plane, AvPlot *chart, AvTracer *t, const Bowl *bowl, double start_x,
                             double start_y, double rate, double tolerance, int max_steps) {
  double x = start_x;
  double y = start_y;
  const int guess = av_plane_add_labelled(plane, x, y, "guess", "dot");
  av_plane_path(plane, "trail", ((double[]){x, y}), 1, false, NULL);
  av_plot_add(chart, "value", 0, value(bowl, x, y));

  for (int step = 1; step <= max_steps; step++) {
    av_set(t, "step", av_int(step));
    av_plane_probe(plane, guess);
    double gx, gy;
    gradient(bowl, x, y, &gx, &gy);
    const double slope = sqrt(gx * gx + gy * gy);
    av_set(t, "slope", av_real(slope));
    if (slope < tolerance) {
      av_plane_mark(plane, guess, "done");
      return;
    }

    // Step against the gradient: downhill, and further where the ground is steeper.
    x = x - rate * gx;
    y = y - rate * gy;
    // A step that would leave the map stops at its edge.
    x = fmin(fmax(x, av_plane_x_min(plane)), av_plane_x_max(plane));
    y = fmin(fmax(y, av_plane_y_min(plane)), av_plane_y_max(plane));
    av_plane_move(plane, guess, x, y);
    av_plane_extend(plane, "trail", x, y);
    av_plot_add(chart, "value", step, value(bowl, x, y));
  }

  av_note(t, "Out of steps, and the ground here is still not flat");
}

static void run(const AvJson *input, AvTracer *t) {
  const AvJson *shape = av_get(input, "bowl");
  const Bowl bowl = {av_at_real(shape, 0), av_at_real(shape, 1), av_at_real(shape, 2), av_at_real(shape, 3)};
  AvPlane *plane = av_plane(t, "landscape", av_get(input, "plane"));
  av_plane_field(plane, 33, 33, field, (void *)&bowl, true);
  av_note(t, "On this landscape lower is better: the aim is the bottom of the bowl");
  const char *series[] = {"value"};
  AvPlot *chart = av_plot(t, "value", series, 1, "step", "value");
  gradient_descent(plane, chart, t, &bowl, av_at_real(av_get(input, "start"), 0), av_at_real(av_get(input, "start"), 1),
                   av_get_real(input, "rate"), av_get_real(input, "tolerance"), (int)av_get_int(input, "max_steps"));
}

ALGOVIZ_TOPIC("optimization/gradient-descent", run);
