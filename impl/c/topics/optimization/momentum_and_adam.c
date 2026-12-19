// Momentum and Adam: gradient descent that remembers its earlier steps, raced against the plain kind.
#include <math.h>

#include "algoviz/topic.h"

// A surface. With dx and dy measured from (cx, cy), f = a·dx² + b·dy² + q·dy⁴.
// Positive a and b make a bowl. A negative b with a positive q makes a saddle:
// a ridge along dy = 0 with a trough on either side of it.
typedef struct {
  double cx, cy, a, b, q;
} Surface;

// The trail of each method is drawn in the colour its line has on the chart.
static const char *const trail_colours[3] = {"tree", "active", "done"};

// The function to minimise. Lower is better.
static double value(const Surface *surface, double x, double y) {
  const double dx = x - surface->cx;
  const double dy = y - surface->cy;
  return surface->a * dx * dx + surface->b * dy * dy + surface->q * dy * dy * dy * dy;
}

// The surface as a field over the plane.
static double field(void *context, double x, double y) { return value(context, x, y); }

// The slope at a position: how fast the value rises along x and along y. It points uphill.
static void gradient(const Surface *surface, double x, double y, double *gx, double *gy) {
  const double dx = x - surface->cx;
  const double dy = y - surface->cy;
  *gx = 2.0 * surface->a * dx;
  *gy = 2.0 * surface->b * dy + 4.0 * surface->q * dy * dy * dy;
}

// A way of turning the gradient where it stands into the step to take.
typedef enum { PLAIN, MOMENTUM, ADAM } Kind;

typedef struct {
  Kind kind;
  double rate;
  double keep;                    // momentum: the fraction of the last step kept
  double vx, vy;                  // momentum: the velocity
  double beta1, beta2, epsilon;   // Adam
  double mean[2];                 // running mean of each slope
  double square[2];               // running mean of each slope squared
  double weight1;                 // beta1 to the power of the number of steps taken
  double weight2;                 // beta2 to the same power
} Method;

static void method_step(Method *m, double gx, double gy, double *dx, double *dy) {
  if (m->kind == PLAIN) {
    // Plain gradient descent: every step is the rate times the gradient, downhill.
    *dx = -m->rate * gx;
    *dy = -m->rate * gy;
  } else if (m->kind == MOMENTUM) {
    // Gradient descent with a velocity: each step keeps a fraction of the step before it.
    // Slopes that keep their sign add up; slopes that keep changing sign cancel.
    m->vx = m->keep * m->vx - m->rate * gx;
    m->vy = m->keep * m->vy - m->rate * gy;
    *dx = m->vx;
    *dy = m->vy;
  } else {
    // Adam: for each coordinate, a running mean of the slope divided by its typical size.
    m->weight1 *= m->beta1;
    m->weight2 *= m->beta2;
    const double slopes[2] = {gx, gy};
    double move[2] = {0.0, 0.0};
    for (int k = 0; k < 2; k++) {
      const double slope = slopes[k];
      m->mean[k] = m->beta1 * m->mean[k] + (1.0 - m->beta1) * slope;
      m->square[k] = m->beta2 * m->square[k] + (1.0 - m->beta2) * slope * slope;
      // Both means start at zero, which drags them low at first. Dividing by one
      // minus the weight undoes exactly that.
      const double mean = m->mean[k] / (1.0 - m->weight1);
      const double square = m->square[k] / (1.0 - m->weight2);
      move[k] = -m->rate * mean / (sqrt(square) + m->epsilon);
    }
    *dx = move[0];
    *dy = move[1];
  }
}

// Run every method from the same start, one step each in turn.
//
// A method has settled, and takes no more steps, once the slope where it stands is below the tolerance.
static void race(AvPlane *plane, AvPlot *chart, AvTracer *t, const Surface *surface, double start_x, double start_y,
                 const char *const *names, Method *methods, int count, double tolerance, int max_steps) {
  double *xs = AV_NEW(double, count);
  double *ys = AV_NEW(double, count);
  bool *settled = AV_NEW(bool, count);
  int *points = AV_NEW(int, count);
  for (int k = 0; k < count; k++) {
    xs[k] = start_x;
    ys[k] = start_y;
  }
  for (int k = 0; k < count; k++) {
    const int point = av_plane_add_labelled(plane, xs[k], ys[k], names[k], "dot");
    av_plane_group(plane, point, k);
    av_plane_path(plane, av_format("%s trail", names[k]), ((double[]){xs[k], ys[k]}), 1, false, trail_colours[k % 3]);
    av_plot_add(chart, names[k], 0, value(surface, xs[k], ys[k]));
    points[k] = point;
  }

  int running = count;
  for (int step = 1; step <= max_steps; step++) {
    if (running == 0) break;
    av_set(t, "step", av_int(step));
    for (int k = 0; k < count; k++) {
      if (settled[k]) continue;
      double gx, gy;
      gradient(surface, xs[k], ys[k], &gx, &gy);
      if (sqrt(gx * gx + gy * gy) < tolerance) {
        settled[k] = true;
        running--;
        av_set(t, av_format("%s settled after", names[k]), av_int(step - 1));
        continue;
      }

      double dx, dy;
      method_step(&methods[k], gx, gy, &dx, &dy);
      // A step that would leave the map stops at its edge.
      xs[k] = fmin(fmax(xs[k] + dx, av_plane_x_min(plane)), av_plane_x_max(plane));
      ys[k] = fmin(fmax(ys[k] + dy, av_plane_y_min(plane)), av_plane_y_max(plane));
      av_plane_move(plane, points[k], xs[k], ys[k]);
      av_plane_extend(plane, av_format("%s trail", names[k]), xs[k], ys[k]);
      av_plot_add(chart, names[k], step, value(surface, xs[k], ys[k]));
    }
  }
}

static void run(const AvJson *input, AvTracer *t) {
  const AvJson *shape = av_get(input, "surface");
  const Surface surface = {av_at_real(shape, 0), av_at_real(shape, 1), av_at_real(shape, 2), av_at_real(shape, 3),
                           av_at_real(shape, 4)};
  AvPlane *plane = av_plane(t, "landscape", av_get(input, "plane"));
  av_plane_field(plane, 33, 33, field, (void *)&surface, false);
  av_note(t, "Lower is better: all three methods start together and look for the lowest ground");
  const char *const names[3] = {"plain", "momentum", "Adam"};
  AvPlot *chart = av_plot(t, "value", names, 3, "step", "value");
  Method methods[3] = {
      {.kind = PLAIN, .rate = av_get_real(input, "rate")},
      {.kind = MOMENTUM, .rate = av_get_real(input, "rate"), .keep = av_get_real(input, "momentum")},
      {.kind = ADAM,
       .rate = av_get_real(input, "adam_rate"),
       .beta1 = av_get_real(input, "beta1"),
       .beta2 = av_get_real(input, "beta2"),
       .epsilon = av_get_real(input, "epsilon"),
       .weight1 = 1.0,
       .weight2 = 1.0},
  };
  race(plane, chart, t, &surface, av_at_real(av_get(input, "start"), 0), av_at_real(av_get(input, "start"), 1), names,
       methods, 3, av_get_real(input, "tolerance"), (int)av_get_int(input, "max_steps"));
}

ALGOVIZ_TOPIC("optimization/momentum-and-adam", run);
