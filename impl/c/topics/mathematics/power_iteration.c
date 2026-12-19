// Power iteration: multiply a vector by a matrix again and again, rescaling it to length 1, and it turns towards
// the direction the matrix stretches most: the eigenvector of the eigenvalue largest in size.
//
// Write the start as a mix of eigenvectors. Each multiplication scales every part by its eigenvalue, so
// after k steps the part along the dominant eigenvector has grown by its eigenvalue to the power k, more
// than any other. The Rayleigh quotient v · Av of the unit vector v then estimates that eigenvalue.
#include <math.h>
#include <stdbool.h>

#include "algoviz/topic.h"

// Put the dominant eigenvalue of the 2×2 matrix in *eigenvalue and return true, or return false if the vector
// has not settled after max_steps.
//
// The vector has settled when a step turns it by less than tolerance (allowing it to flip, which a
// negative eigenvalue does at every step).
static bool power_iteration(AvGrid *matrix, double vx, double vy, double tolerance, int max_steps, AvPlane *plane,
                            AvPlot *chart, AvTracer *t, double *eigenvalue) {
  const double a = av_grid_get_real(matrix, 0, 0);
  const double b = av_grid_get_real(matrix, 0, 1);
  const double c = av_grid_get_real(matrix, 1, 0);
  const double d = av_grid_get_real(matrix, 1, 1);
  double length = sqrt(vx * vx + vy * vy);
  vx /= length;
  vy /= length;
  int point = av_plane_add_labelled(plane, vx, vy, "v0", "dot");
  av_plane_path(plane, "vector v", ((double[]){0.0, 0.0, vx, vy}), 2, false, "active");
  for (int step = 1; step <= max_steps; step++) {
    double wx = a * vx + b * vy;
    double wy = c * vx + d * vy;
    av_plane_path(plane, "image A v", ((double[]){0.0, 0.0, wx, wy}), 2, false, "frontier");
    const double rayleigh = vx * wx + vy * wy;  // v · Av, with v of length 1
    av_plot_add(chart, "Rayleigh quotient", step, rayleigh);
    av_set(t, "Rayleigh quotient", av_real(rayleigh));
    length = sqrt(wx * wx + wy * wy);
    if (length == 0.0) {
      av_note(t, "A v is zero: v lies along an eigenvector whose eigenvalue is 0, and there is nothing to rescale");
      return false;
    }
    wx /= length;
    wy /= length;
    // How far v turned: the smaller of |w − v|² and |w + v|², so that a flip to −v counts as no turn.
    const double minus = (wx - vx) * (wx - vx) + (wy - vy) * (wy - vy);
    const double plus = (wx + vx) * (wx + vx) + (wy + vy) * (wy + vy);
    const double turned = plus < minus ? plus : minus;
    vx = wx;
    vy = wy;
    av_plane_mark(plane, point, "visited");
    point = av_plane_add_labelled(plane, vx, vy, av_format("v%d", step), "dot");
    av_plane_path(plane, "vector v", ((double[]){0.0, 0.0, vx, vy}), 2, false, "active");
    if (turned <= tolerance * tolerance) {
      av_plane_path(plane, "image A v", NULL, 0, false, NULL);
      av_plane_mark(plane, point, "path");
      *eigenvalue = rayleigh;
      return true;
    }
  }
  av_notef(t, "After %d steps v is still turning: no single direction has taken over", max_steps);
  return false;
}

// Points around the circle of radius 1, where every rescaled vector ends, as x0, y0, x1, y1, ...
static double *unit_circle(int segments) {
  double *circle = AV_NEW(double, 2 * segments);
  for (int k = 0; k < segments; k++) {
    const double angle = 2.0 * AV_PI * k / segments;
    circle[2 * k] = av_cos(angle);
    circle[2 * k + 1] = av_sin(angle);
  }
  return circle;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "active", "Vector v");
  av_legend(t, "frontier", "Image A v");
  AvPlane *plane = av_plane(t, "vectors", av_get(input, "plane"));
  av_plane_path(plane, "unit circle", unit_circle(48), 48, true, NULL);
  AvJson *spec = av_json_object();
  av_json_put(spec, "values", av_json(av_get(input, "matrix")));
  av_json_put(spec, "row_labels", av_str_list(((const char *[]){"1", "2"}), 2));
  av_json_put(spec, "col_labels", av_str_list(((const char *[]){"1", "2"}), 2));
  AvGrid *matrix = av_grid(t, "A", spec);
  AvPlot *chart =
      av_plot(t, "estimates", ((const char *[]){"Rayleigh quotient", "dominant eigenvalue"}), 2, "step", "estimate");
  const int max_steps = (int)av_get_int(input, "max_steps");
  if (av_has(input, "eigenvalue")) {  // the answer, when known, drawn as a level line to compare against
    av_plot_add(chart, "dominant eigenvalue", 1, av_get_real(input, "eigenvalue"));
    av_plot_add(chart, "dominant eigenvalue", max_steps, av_get_real(input, "eigenvalue"));
  }
  const AvJson *start = av_get(input, "start");
  double eigenvalue;
  power_iteration(matrix, av_at_real(start, 0), av_at_real(start, 1), av_get_real(input, "tolerance"), max_steps,
                  plane, chart, t, &eigenvalue);
}

ALGOVIZ_TOPIC("mathematics/power-iteration", run);
