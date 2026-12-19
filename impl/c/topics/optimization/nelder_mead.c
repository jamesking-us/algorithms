// Nelder-Mead: move a triangle downhill by reflecting, expanding, contracting and shrinking it, using values alone.
#include <string.h>

#include "algoviz/topic.h"

// A surface: with dx and dy measured from (cx, cy), f = a·dx² + b·dy² + c·dx·dy + bend·(y − x²)².
// The first three terms make a tilted bowl; the last bends its floor into a curved valley along y = x².
typedef struct {
  double cx, cy, a, b, c, bend;
} Surface;

#define REFLECT 1.0   // the reflected point is as far beyond the centroid as the worst corner is before it
#define EXPAND 2.0    // an expansion goes twice as far
#define CONTRACT 0.5  // a contraction goes half as far
#define SHRINK 0.5    // a shrink halves every corner's distance to the best one

// The function to minimise. Lower is better.
static double value(const Surface *s, double x, double y) {
  const double dx = x - s->cx;
  const double dy = y - s->cy;
  const double ridge = y - x * x;
  return s->a * dx * dx + s->b * dy * dy + s->c * dx * dy + s->bend * ridge * ridge;
}

// The surface as a field over the plane.
static double field(void *context, double x, double y) { return value(context, x, y); }

// The corners from best (lowest value) to worst. Of equal values the earlier corner ranks higher.
static void ranking(const double values[3], int order[3]) {
  order[0] = 0;
  order[1] = 1;
  order[2] = 2;
  for (int i = 1; i < 3; i++) {
    for (int k = i; k > 0 && values[order[k]] < values[order[k - 1]]; k--) {
      const int swap = order[k];
      order[k] = order[k - 1];
      order[k - 1] = swap;
    }
  }
}

static double *triangle(const double xs[3], const double ys[3]) {
  double *out = AV_NEW(double, 6);
  for (int k = 0; k < 3; k++) {
    out[2 * k] = xs[k];
    out[2 * k + 1] = ys[k];
  }
  return out;
}

// Improve the triangle until its corners' values differ by less than the tolerance. Mark the best corner.
static void nelder_mead(AvPlane *plane, AvPlot *chart, AvTracer *t, const Surface *surface, const AvJson *start,
                        double tolerance, int max_iterations) {
  double xs[3];
  double ys[3];
  double values[3];
  int corners[3];
  for (int k = 0; k < 3; k++) {
    xs[k] = av_at_real(av_at(start, k), 0);
    ys[k] = av_at_real(av_at(start, k), 1);
    corners[k] = av_plane_add_labelled(plane, xs[k], ys[k], av_format("%c", "ABC"[k]), "dot");
    av_plane_probe(plane, corners[k]);
    values[k] = value(surface, xs[k], ys[k]);
  }
  av_plane_path(plane, "simplex", triangle(xs, ys), 3, true, NULL);
  const char *roles[3] = {"idle", "idle", "idle"};
  int evaluations = 3;

  for (int iteration = 0; iteration <= max_iterations; iteration++) {
    int order[3];
    ranking(values, order);
    const int best = order[0], middle = order[1], worst = order[2];
    // Colour the best and the worst corner, changing only the marks that are out of date.
    const int wanted_corner[3] = {best, middle, worst};
    const char *const wanted_role[3] = {"done", "idle", "active"};
    for (int w = 0; w < 3; w++) {
      const int corner = wanted_corner[w];
      const char *role = wanted_role[w];
      if (strcmp(roles[corner], role) != 0) {
        roles[corner] = role;
        av_plane_mark(plane, corners[corner], role);
      }
    }
    av_plot_add(chart, "best value", iteration, values[best]);
    if (values[worst] - values[best] < tolerance) {
      av_note(t, "The corners' values agree to within the tolerance: the triangle has closed in on a minimum");
      break;
    }
    if (iteration == max_iterations) {
      av_notef(t, "Reached the iterations limit, %d", max_iterations);
      break;
    }
    av_set(t, "iteration", av_int(iteration + 1));

    // Everything happens on the line from the worst corner through the centroid of the other two.
    const double ox = (xs[best] + xs[middle]) / 2.0;
    const double oy = (ys[best] + ys[middle]) / 2.0;
    const double rx = ox + REFLECT * (ox - xs[worst]);
    const double ry = oy + REFLECT * (oy - ys[worst]);
    const int reflected = av_plane_add_labelled(plane, rx, ry, "reflect", "diamond");
    av_plane_probe(plane, reflected);
    const double reflected_value = value(surface, rx, ry);
    evaluations++;
    int trials[2] = {reflected, 0};
    int trial_count = 1;
    double new_x = rx;
    double new_y = ry;
    double new_value = reflected_value;
    const char *move = "reflect";

    if (reflected_value < values[best]) {
      // Better than every corner: this direction is good, so try going twice as far.
      const double ex = ox + EXPAND * (rx - ox);
      const double ey = oy + EXPAND * (ry - oy);
      const int expanded = av_plane_add_labelled(plane, ex, ey, "expand", "diamond");
      av_plane_probe(plane, expanded);
      const double expanded_value = value(surface, ex, ey);
      evaluations++;
      trials[trial_count++] = expanded;
      if (expanded_value < reflected_value) {
        av_plane_mark(plane, reflected, "rejected");
        new_x = ex;
        new_y = ey;
        new_value = expanded_value;
        move = "expand";
      } else {
        av_plane_mark(plane, expanded, "rejected");
      }
    } else if (reflected_value >= values[middle]) {
      // No better than the middle corner: the step was too long. Try a point between.
      double cx = 0.0;
      double cy = 0.0;
      double to_beat = 0.0;
      if (reflected_value < values[worst]) {
        cx = ox + CONTRACT * (rx - ox);  // outside: halfway out towards the reflected point
        cy = oy + CONTRACT * (ry - oy);
        to_beat = reflected_value;
      } else {
        cx = ox + CONTRACT * (xs[worst] - ox);  // inside: halfway back towards the worst corner
        cy = oy + CONTRACT * (ys[worst] - oy);
        to_beat = values[worst];
      }
      const int contracted = av_plane_add_labelled(plane, cx, cy, "contract", "diamond");
      av_plane_probe(plane, contracted);
      const double contracted_value = value(surface, cx, cy);
      evaluations++;
      trials[trial_count++] = contracted;
      av_plane_mark(plane, reflected, "rejected");
      if (contracted_value < to_beat) {
        new_x = cx;
        new_y = cy;
        new_value = contracted_value;
        move = "contract";
      } else {
        av_plane_mark(plane, contracted, "rejected");
        move = "shrink";
      }
    }

    av_set(t, "move", av_str(move));
    if (strcmp(move, "shrink") == 0) {
      // Nothing on the line helps: pull both other corners halfway towards the best one.
      av_plane_remove_all(plane, trials, trial_count);
      const int pulled[2] = {middle, worst};
      for (int p = 0; p < 2; p++) {
        const int k = pulled[p];
        xs[k] = xs[best] + SHRINK * (xs[k] - xs[best]);
        ys[k] = ys[best] + SHRINK * (ys[k] - ys[best]);
        av_plane_move(plane, corners[k], xs[k], ys[k]);
        av_plane_probe(plane, corners[k]);
        values[k] = value(surface, xs[k], ys[k]);
        evaluations++;
      }
    } else {
      // The worst corner jumps to the accepted point.
      xs[worst] = new_x;
      ys[worst] = new_y;
      values[worst] = new_value;
      av_plane_move(plane, corners[worst], new_x, new_y);
      av_plane_remove_all(plane, trials, trial_count);
    }
    av_plane_path(plane, "simplex", triangle(xs, ys), 3, true, NULL);
    av_set(t, "evaluations", av_int(evaluations));
  }

  int order[3];
  ranking(values, order);
  av_plane_mark(plane, corners[order[0]], "path");
}

static void run(const AvJson *input, AvTracer *t) {
  const AvJson *shape = av_get(input, "surface");
  const Surface surface = {av_at_real(shape, 0), av_at_real(shape, 1), av_at_real(shape, 2),
                           av_at_real(shape, 3), av_at_real(shape, 4), av_at_real(shape, 5)};
  AvPlane *plane = av_plane(t, "landscape", av_get(input, "plane"));
  av_plane_field(plane, 41, 41, field, (void *)&surface, false);
  av_legend(t, "done", "Best corner");
  av_legend(t, "active", "Worst corner");
  av_note(t, "Lower is better. The method sees only values at points, never a slope");
  const char *series[] = {"best value"};
  AvPlot *chart = av_plot(t, "progress", series, 1, "iteration", "value");
  nelder_mead(plane, chart, t, &surface, av_get(input, "start"), av_get_real(input, "tolerance"),
              (int)av_get_int(input, "max_iterations"));
}

ALGOVIZ_TOPIC("optimization/nelder-mead", run);
