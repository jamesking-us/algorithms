// Newton's method for minimization: model the function by its quadratic bowl and jump to the bottom.
//
// At each point take the gradient g and the Hessian H (the second derivatives) and solve
// H·d = −g for the step d. Near a minimum this squares the error at every step. Where H is not
// positive definite the bowl is a saddle or a cap and the jump goes the wrong way; the damped
// version then adds a multiple of the identity to H, and halves the step until f goes down.
#include <math.h>

#include "algoviz/topic.h"

#define LN10 2.302585092994046
enum { MAX_HALVINGS = 30 };

// A surface is [well, pull, valley, bend]:
// f = well·(x² − 1)² + pull·(x − 1)² + valley·(y − bend·x²)²
// a double well in x, a pull towards x = 1, and a valley along the curve y = bend·x².
typedef struct {
  double well, pull, valley, bend;
} Surface;

// The function to minimise. Lower is better.
static double value(const Surface *s, double x, double y) {
  const double w = x * x - 1.0;
  const double r = y - s->bend * x * x;
  return s->well * w * w + s->pull * (x - 1.0) * (x - 1.0) + s->valley * r * r;
}

// What the picture shows: log(1 + f).
static double field(void *context, double x, double y) { return av_log(1.0 + value(context, x, y)); }

// The first derivatives: which way and how steeply f rises.
static void gradient(const Surface *s, double x, double y, double *gx, double *gy) {
  const double r = y - s->bend * x * x;
  *gx = 4.0 * s->well * x * (x * x - 1.0) + 2.0 * s->pull * (x - 1.0) - 4.0 * s->valley * s->bend * x * r;
  *gy = 2.0 * s->valley * r;
}

// The second derivatives (hxx, hxy, hyy): how the slope itself changes. H is symmetric.
static void hessian(const Surface *s, double x, double y, double *hxx, double *hxy, double *hyy) {
  const double r = y - s->bend * x * x;
  *hxx = s->well * (12.0 * x * x - 4.0) + 2.0 * s->pull - 4.0 * s->valley * s->bend * r +
         8.0 * s->valley * s->bend * s->bend * x * x;
  *hxy = -4.0 * s->valley * s->bend * x;
  *hyy = 2.0 * s->valley;
}

// What the quadratic model looks like, from the signs of det H and hxx.
static const char *shape(double hxx, double hxy, double hyy) {
  const double det = hxx * hyy - hxy * hxy;
  if (det > 0) return hxx > 0 ? "positive definite: a bowl" : "negative definite: a cap";
  return det < 0 ? "indefinite: a saddle" : "singular: a trough";
}

// log₁₀ of the length of the gradient, from its square, so that no square root is needed.
static double slope_digits(double gx, double gy) {
  double gg = gx * gx + gy * gy;
  if (gg < 1e-32) gg = 1e-32;
  return av_log(gg) / (2.0 * LN10);
}

static double clamp(double v, double low, double high) { return fmin(fmax(v, low), high); }

static void show(AvGrid *table, int row, double a, double b) {
  av_grid_set_real(table, row, 0, a);
  av_grid_set_real(table, row, 1, b);
}

// Newton's method and gradient descent from the same start, a step each in turn.
static void race(AvPlane *plane, AvGrid *table, AvPlot *chart, AvTracer *t, const Surface *s, double start_x,
                 double start_y, bool damped, double rate, double tolerance, int max_steps) {
  const double limit = tolerance * tolerance;  // compare squared lengths, so no square root is needed
  double x = start_x;
  double y = start_y;
  const int newton = av_plane_add_labelled(plane, x, y, "Newton", "dot");
  av_plane_path(plane, "Newton trail", ((double[]){x, y}), 1, false, "path");
  double gd_x = start_x;
  double gd_y = start_y;
  const int descent = av_plane_add_labelled(plane, gd_x, gd_y, "gradient descent", "dot");
  av_plane_path(plane, "descent trail", ((double[]){gd_x, gd_y}), 1, false, "visited");
  double gx, gy;
  gradient(s, x, y, &gx, &gy);
  av_plot_add(chart, "Newton", 0, slope_digits(gx, gy));
  av_plot_add(chart, "gradient descent", 0, slope_digits(gx, gy));
  bool newton_running = gx * gx + gy * gy >= limit;
  bool descent_running = newton_running;

  for (int step = 1; step <= max_steps; step++) {
    if (!newton_running && !descent_running) break;
    av_set(t, "step", av_int(step));
    if (newton_running) {
      av_plane_probe(plane, newton);
      gradient(s, x, y, &gx, &gy);
      double hxx, hxy, hyy;
      hessian(s, x, y, &hxx, &hxy, &hyy);
      show(table, 0, gx, gy);
      show(table, 1, hxx, hxy);
      show(table, 2, hxy, hyy);
      av_set(t, "Hessian", av_str(shape(hxx, hxy, hyy)));
      // Damping: shift H by a multiple of the identity until it is a bowl.
      double shift = 0.0;
      if (damped) {
        while (!(hxx + shift > 0 && (hxx + shift) * (hyy + shift) - hxy * hxy > 0)) {
          shift = shift == 0.0 ? 1.0 : 2.0 * shift;
        }
        av_set(t, "shift", av_real(shift));
      }
      const double a = hxx + shift;
      const double d = hyy + shift;
      const double det = a * d - hxy * hxy;
      if (det == 0.0) {
        av_note(t, "The Hessian is singular: H·d = −g has no single solution");
        newton_running = false;
      } else {
        // Solve H·d = −g by Cramer's rule.
        const double dx = -(d * gx - hxy * gy) / det;
        const double dy = -(a * gy - hxy * gx) / det;
        show(table, 3, dx, dy);
        double alpha = 1.0;
        if (damped) {  // halve the step until f goes down
          const double here = value(s, x, y);
          int halvings = 0;
          while (value(s, x + alpha * dx, y + alpha * dy) > here && halvings < MAX_HALVINGS) {
            alpha = alpha / 2.0;
            halvings++;
          }
          av_set(t, "step length", av_real(alpha));
        }
        const double nx = clamp(x + alpha * dx, av_plane_x_min(plane), av_plane_x_max(plane));
        const double ny = clamp(y + alpha * dy, av_plane_y_min(plane), av_plane_y_max(plane));
        av_plane_path(plane, "Newton step", ((double[]){x, y, nx, ny}), 2, false, "frontier");
        x = nx;
        y = ny;
        av_plane_move(plane, newton, x, y);
        av_plane_extend(plane, "Newton trail", x, y);
        gradient(s, x, y, &gx, &gy);
        av_plot_add(chart, "Newton", step, slope_digits(gx, gy));
        if (gx * gx + gy * gy < limit) {
          newton_running = false;
          av_plane_path(plane, "Newton step", NULL, 0, false, NULL);
          double cxx, cxy, cyy;
          hessian(s, x, y, &cxx, &cxy, &cyy);
          av_set(t, "Hessian", av_str(shape(cxx, cxy, cyy)));
          av_plane_mark(plane, newton, cxx * cyy - cxy * cxy > 0 && cxx > 0 ? "done" : "rejected");
          av_set(t, "Newton stopped after", av_int(step));
        }
      }
    }
    if (descent_running) {
      gradient(s, gd_x, gd_y, &gx, &gy);
      gd_x = clamp(gd_x - rate * gx, av_plane_x_min(plane), av_plane_x_max(plane));
      gd_y = clamp(gd_y - rate * gy, av_plane_y_min(plane), av_plane_y_max(plane));
      av_plane_move(plane, descent, gd_x, gd_y);
      av_plane_extend(plane, "descent trail", gd_x, gd_y);
      gradient(s, gd_x, gd_y, &gx, &gy);
      av_plot_add(chart, "gradient descent", step, slope_digits(gx, gy));
      if (gx * gx + gy * gy < limit) {
        descent_running = false;
        av_plane_mark(plane, descent, "done");
        av_set(t, "gradient descent stopped after", av_int(step));
      }
    }
  }

  if (newton_running || descent_running) av_notef(t, "Reached the steps limit, %d", max_steps);
}

static void run(const AvJson *input, AvTracer *t) {
  const AvJson *given = av_get(input, "surface");
  const Surface s = {av_at_real(given, 0), av_at_real(given, 1), av_at_real(given, 2), av_at_real(given, 3)};
  AvPlane *plane = av_plane(t, "landscape", av_get(input, "plane"));
  av_plane_field(plane, 41, 41, field, (void *)&s, false);
  av_legend(t, "path", "Newton's method");
  av_legend(t, "visited", "Gradient descent");
  av_legend(t, "frontier", "Newton step");
  av_legend(t, "done", "Minimum");
  av_legend(t, "rejected", "Not a minimum");
  av_note(t, "The colours show log(1 + f), so that the floor of a deep valley stands out");
  const char *rows[] = {"gradient g", "Hessian row 1", "Hessian row 2", "step d"};
  const char *columns[] = {"x", "y"};
  AvGrid *table = av_table(t, "Newton", rows, 4, columns, 2);
  const char *series[] = {"gradient descent", "Newton"};
  AvPlot *chart = av_plot(t, "slope", series, 2, "step", "log₁₀ of the slope");
  race(plane, table, chart, t, &s, av_at_real(av_get(input, "start"), 0), av_at_real(av_get(input, "start"), 1),
       av_get_bool(input, "damped"), av_get_real(input, "rate"), av_get_real(input, "tolerance"),
       (int)av_get_int(input, "max_steps"));
}

ALGOVIZ_TOPIC("optimization/newton-optimization", run);
