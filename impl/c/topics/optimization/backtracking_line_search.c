// Backtracking line search: halve a trial step until it lowers the function by enough (the Armijo condition),
// then take it.
#include <math.h>

#include "algoviz/topic.h"

// A surface: with dx and dy measured from (cx, cy), f = a·dx² + b·dy² + c·dx·dy + bend·(y − x²)²:
// a tilted bowl whose floor the last term bends.
typedef struct {
  double cx, cy, a, b, c, bend;
} Surface;

enum { SAMPLES = 32 };  // points on the drawn slice
enum { MAX_HALVINGS = 30 };

// The function to minimise. Lower is better.
static double value(const Surface *s, double x, double y) {
  const double dx = x - s->cx;
  const double dy = y - s->cy;
  const double ridge = y - x * x;
  return s->a * dx * dx + s->b * dy * dy + s->c * dx * dy + s->bend * ridge * ridge;
}

// The surface as a field over the plane.
static double field(void *context, double x, double y) { return value(context, x, y); }

// The slope along x and along y.
static void gradient(const Surface *s, double x, double y, double *gx, double *gy) {
  const double dx = x - s->cx;
  const double dy = y - s->cy;
  const double ridge = y - x * x;
  *gx = 2.0 * s->a * dx + s->c * dy - 4.0 * s->bend * x * ridge;
  *gy = 2.0 * s->b * dy + s->c * dx + 2.0 * s->bend * ridge;
}

static double clamp(double v, double low, double high) { return fmin(fmax(v, low), high); }

// Gradient descent whose every step length is found by backtracking.
//
// The slice shows the function along the downhill direction, rescaled so that the first trial step is 1
// wide and the drop the slope predicts for it is 1 deep: the tangent line always runs from (0, 0) to
// (1, −1), and the Armijo line from (0, 0) to (1, −sufficient).
static void descend(AvPlane *landscape, AvPlane *slice, AvPlot *chart, AvTracer *t, const Surface *surface,
                    double start_x, double start_y, double first_step, double sufficient, double tolerance,
                    int max_steps) {
  double x = start_x;
  double y = start_y;
  const int walker = av_plane_add_labelled(landscape, x, y, "x", "dot");
  av_plane_path(landscape, "trail", ((double[]){x, y}), 1, false, "path");
  double here = value(surface, x, y);
  av_plot_add(chart, "value", 0, here);
  const double limit = tolerance * tolerance;  // compare squared slopes, so no square root is needed
  AvInts trials = {0};
  int evaluations = 0;

  for (int step = 1; step <= max_steps; step++) {
    av_plane_probe(landscape, walker);
    double gx, gy;
    gradient(surface, x, y, &gx, &gy);
    const double slope2 = gx * gx + gy * gy;  // the slope along the downhill direction is −slope2
    if (slope2 < limit) {
      av_note(t, "The slope is below the tolerance: stop");
      return;
    }
    av_set(t, "step", av_int(step));
    av_plane_remove_all(slice, trials.items, trials.len);
    trials.len = 0;
    const double scale = first_step * slope2;  // the drop the tangent predicts for the first trial step
    double curve[2 * (SAMPLES + 1)];
    for (int k = 0; k <= SAMPLES; k++) {
      const double share = (double)k / SAMPLES;
      const double along = value(surface, x - first_step * share * gx, y - first_step * share * gy);
      curve[2 * k] = share;
      curve[2 * k + 1] = clamp((along - here) / scale, av_plane_y_min(slice), av_plane_y_max(slice));
    }
    av_plane_path(slice, "f along the step", curve, SAMPLES + 1, false, NULL);

    double alpha = first_step;
    int halvings = 0;
    const int trial = av_plane_add_labelled(landscape, x, y, "trial", "diamond");
    double tx = x;
    double ty = y;
    double there = here;
    while (true) {
      tx = x - alpha * gx;
      ty = y - alpha * gy;
      av_plane_move(landscape, trial, clamp(tx, av_plane_x_min(landscape), av_plane_x_max(landscape)),
                    clamp(ty, av_plane_y_min(landscape), av_plane_y_max(landscape)));
      there = value(surface, tx, ty);
      evaluations++;
      const int point = av_plane_add_labelled(
          slice, alpha / first_step, clamp((there - here) / scale, av_plane_y_min(slice), av_plane_y_max(slice)), NULL,
          "diamond");
      av_plane_probe(slice, point);
      av_push(&trials, point);
      // Armijo: the step must achieve at least a fixed share of the drop the slope promises.
      if (there <= here - sufficient * alpha * slope2) {
        av_plane_mark(slice, point, "done");
        break;
      }
      av_plane_mark(slice, point, "rejected");
      if (halvings == MAX_HALVINGS) {
        av_note(t, "The step has shrunk to nothing without enough decrease: stop");
        av_plane_remove(landscape, trial);
        return;
      }
      alpha = alpha / 2.0;
      halvings++;
    }
    av_set(t, "halvings", av_int(halvings));
    av_set(t, "step size", av_real(alpha));
    av_set(t, "evaluations", av_int(evaluations));
    av_plane_remove(landscape, trial);
    x = tx;
    y = ty;
    here = there;
    av_plane_move(landscape, walker, x, y);
    av_plane_extend(landscape, "trail", x, y);
    av_plot_add(chart, "value", step, here);
  }

  av_notef(t, "Reached the steps limit, %d", max_steps);
}

static void run(const AvJson *input, AvTracer *t) {
  const AvJson *shape = av_get(input, "surface");
  const Surface surface = {av_at_real(shape, 0), av_at_real(shape, 1), av_at_real(shape, 2),
                           av_at_real(shape, 3), av_at_real(shape, 4), av_at_real(shape, 5)};
  AvPlane *landscape = av_plane(t, "landscape", av_get(input, "plane"));
  av_plane_field(landscape, 41, 41, field, (void *)&surface, false);
  AvPlane *slice = av_plane(t, "slice", av_get(input, "slice"));
  const double sufficient = av_get_real(input, "sufficient");
  av_plane_path(slice, "tangent", ((double[]){0.0, 0.0, 1.0, -1.0}), 2, false, NULL);
  av_plane_path(slice, "Armijo line", ((double[]){0.0, 0.0, 1.0, -sufficient}), 2, false, "frontier");
  av_legend(t, "frontier", "Armijo line");
  av_legend(t, "done", "Accepted step");
  av_note(t, "Lower is better. Each step goes downhill; the slice below shows the function along that direction");
  const char *series[] = {"value"};
  AvPlot *chart = av_plot(t, "value", series, 1, "step", "value");
  descend(landscape, slice, chart, t, &surface, av_at_real(av_get(input, "start"), 0),
          av_at_real(av_get(input, "start"), 1), av_get_real(input, "first_step"), sufficient,
          av_get_real(input, "tolerance"), (int)av_get_int(input, "max_steps"));
}

ALGOVIZ_TOPIC("optimization/backtracking-line-search", run);
