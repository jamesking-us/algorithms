// Coordinate descent: minimise along one axis at a time, raced against gradient descent from the same start.
#include <math.h>

#include "algoviz/topic.h"

// f = a·dx² + b·dy² + c·dx·dy with dx and dy measured from the bowl's lowest point (cx, cy).
// The cross term c tilts the bowl away from the axes; 4ab > c² keeps it a bowl.
typedef struct {
  double cx, cy, a, b, c;
} Bowl;

// The function to minimise. Lower is better.
static double value(const Bowl *bowl, double x, double y) {
  const double dx = x - bowl->cx;
  const double dy = y - bowl->cy;
  return bowl->a * dx * dx + bowl->b * dy * dy + bowl->c * dx * dy;
}

// The bowl as a field over the plane.
static double field(void *context, double x, double y) { return value(context, x, y); }

// The slope along x and along y.
static void gradient(const Bowl *bowl, double x, double y, double *gx, double *gy) {
  const double dx = x - bowl->cx;
  const double dy = y - bowl->cy;
  *gx = 2.0 * bowl->a * dx + bowl->c * dy;
  *gy = 2.0 * bowl->b * dy + bowl->c * dx;
}

// The lowest point of the bowl along the horizontal line through y: where the slope along x is zero.
static double best_x(const Bowl *bowl, double y) { return bowl->cx - bowl->c * (y - bowl->cy) / (2.0 * bowl->a); }

// The lowest point along the vertical line through x.
static double best_y(const Bowl *bowl, double x) { return bowl->cy - bowl->c * (x - bowl->cx) / (2.0 * bowl->b); }

// One step of each method in turn until both have settled or the steps run out.
static void race(AvPlane *plane, AvPlot *chart, AvTracer *t, const Bowl *bowl, double start_x, double start_y,
                 double rate, double tolerance, int max_steps) {
  double cd_x = start_x;
  double cd_y = start_y;
  double gd_x = start_x;
  double gd_y = start_y;
  const int coordinate = av_plane_add_labelled(plane, cd_x, cd_y, "coordinate", "dot");
  av_plane_path(plane, "coordinate trail", ((double[]){cd_x, cd_y}), 1, false, "tree");
  const int gradient_walker = av_plane_add_labelled(plane, gd_x, gd_y, "gradient", "dot");
  av_plane_path(plane, "gradient trail", ((double[]){gd_x, gd_y}), 1, false, "active");
  av_plot_add(chart, "coordinate", 0, value(bowl, cd_x, cd_y));
  av_plot_add(chart, "gradient", 0, value(bowl, gd_x, gd_y));
  bool cd_running = true;
  bool gd_running = true;
  const double limit = tolerance * tolerance;  // compare squared slopes, so no square root is needed

  for (int step = 1; step <= max_steps; step++) {
    if (!cd_running && !gd_running) break;
    av_set(t, "step", av_int(step));
    if (cd_running) {
      double gx, gy;
      gradient(bowl, cd_x, cd_y, &gx, &gy);
      if (gx * gx + gy * gy < limit) {
        cd_running = false;
        av_plane_mark(plane, coordinate, "done");
        av_plane_path(plane, "line", NULL, 0, false, NULL);
        av_set(t, "coordinate settled after", av_int(step - 1));
      } else {
        // Odd steps search along x, even steps along y; each jumps straight to the lowest point of its line.
        if (step % 2 == 1) {
          av_plane_path(plane, "line", ((double[]){av_plane_x_min(plane), cd_y, av_plane_x_max(plane), cd_y}), 2, false,
                        "frontier");
          cd_x = best_x(bowl, cd_y);
        } else {
          av_plane_path(plane, "line", ((double[]){cd_x, av_plane_y_min(plane), cd_x, av_plane_y_max(plane)}), 2, false,
                        "frontier");
          cd_y = best_y(bowl, cd_x);
        }
        av_plane_move(plane, coordinate, cd_x, cd_y);
        av_plane_extend(plane, "coordinate trail", cd_x, cd_y);
        av_plot_add(chart, "coordinate", step, value(bowl, cd_x, cd_y));
      }
    }
    if (gd_running) {
      double gx, gy;
      gradient(bowl, gd_x, gd_y, &gx, &gy);
      if (gx * gx + gy * gy < limit) {
        gd_running = false;
        av_plane_mark(plane, gradient_walker, "done");
        av_set(t, "gradient settled after", av_int(step - 1));
      } else {
        // Both coordinates at once, a fixed share of the slope; the edge of the map stops a step.
        gd_x = fmin(fmax(gd_x - rate * gx, av_plane_x_min(plane)), av_plane_x_max(plane));
        gd_y = fmin(fmax(gd_y - rate * gy, av_plane_y_min(plane)), av_plane_y_max(plane));
        av_plane_move(plane, gradient_walker, gd_x, gd_y);
        av_plane_extend(plane, "gradient trail", gd_x, gd_y);
        av_plot_add(chart, "gradient", step, value(bowl, gd_x, gd_y));
      }
    }
  }

  if (cd_running || gd_running) av_notef(t, "Reached the steps limit, %d", max_steps);
}

static void run(const AvJson *input, AvTracer *t) {
  const AvJson *shape = av_get(input, "bowl");
  const Bowl bowl = {av_at_real(shape, 0), av_at_real(shape, 1), av_at_real(shape, 2), av_at_real(shape, 3),
                     av_at_real(shape, 4)};
  AvPlane *plane = av_plane(t, "landscape", av_get(input, "plane"));
  av_plane_field(plane, 41, 41, field, (void *)&bowl, false);
  av_legend(t, "frontier", "Line being searched");
  av_legend(t, "tree", "Coordinate descent");
  av_legend(t, "active", "Gradient descent");
  av_note(t, "Lower is better. Coordinate descent changes one coordinate per step; gradient descent changes both");
  const char *series[] = {"coordinate", "gradient"};
  AvPlot *chart = av_plot(t, "value", series, 2, "step", "value");
  race(plane, chart, t, &bowl, av_at_real(av_get(input, "start"), 0), av_at_real(av_get(input, "start"), 1),
       av_get_real(input, "rate"), av_get_real(input, "tolerance"), (int)av_get_int(input, "max_steps"));
}

ALGOVIZ_TOPIC("optimization/coordinate-descent", run);
