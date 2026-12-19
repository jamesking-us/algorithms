// Runge-Kutta methods: follow the solution of y′ = f(t, y) in steps of size h, comparing Euler's method with RK4.
//
// Euler's method moves along the slope at the start of each step. The classical fourth-order Runge-Kutta
// method (RK4) measures the slope four times, at the start, twice at the middle and at the end, and moves
// along a weighted average of them. Halving h divides Euler's error by about 2 and RK4's by about 16.
#include <math.h>
#include <string.h>

#include "algoviz/topic.h"

// y′ = r·y (exponential growth or decay), or y′ = r·y·(1 − y) (logistic growth).
typedef struct {
  const char *kind;
  double rate;
  double t0;
  double y0;
} Equation;

static double slope(const Equation *f, double t, double y) {
  (void)t;  // neither equation depends on t directly
  if (strcmp(f->kind, "logistic") == 0) {
    return f->rate * y * (1.0 - y);
  }
  return f->rate * y;
}

// The true solution through (t0, y0), worked out on paper, for measuring the error.
static double exact_at(const Equation *f, double t) {
  const double growth = av_exp(f->rate * (t - f->t0));
  if (strcmp(f->kind, "logistic") == 0) {
    return f->y0 * growth / (1.0 - f->y0 + f->y0 * growth);
  }
  return f->y0 * growth;
}

// One step along the slope at the start.
static double euler_step(const Equation *f, double t, double y, double h) { return y + h * slope(f, t, y); }

// A short line through (t, y) with the given slope, a quarter of a step to either side: x0, y0, x1, y1.
static double *slope_mark(double t, double y, double slope, double h) {
  const double reach = h / 4.0;
  double *line = AV_NEW(double, 4);
  line[0] = t - reach;
  line[1] = y - reach * slope;
  line[2] = t + reach;
  line[3] = y + reach * slope;
  return line;
}

// One step along a weighted average of four slopes, each drawn as a short line where it was measured.
static double rk4_step(const Equation *f, double t, double y, double h, AvPlane *plane) {
  const double half = h / 2.0;
  const double k1 = slope(f, t, y);
  av_plane_path(plane, "slope k1", slope_mark(t, y, k1, h), 2, false, "active");
  const double k2 = slope(f, t + half, y + half * k1);
  av_plane_path(plane, "slope k2", slope_mark(t + half, y + half * k1, k2, h), 2, false, "active");
  const double k3 = slope(f, t + half, y + half * k2);
  av_plane_path(plane, "slope k3", slope_mark(t + half, y + half * k2, k3, h), 2, false, "active");
  const double k4 = slope(f, t + h, y + h * k3);
  av_plane_path(plane, "slope k4", slope_mark(t + h, y + h * k3, k4, h), 2, false, "active");
  return y + h * (k1 + 2.0 * k2 + 2.0 * k3 + k4) / 6.0;
}

// log10 of the error, so that each step down the chart is one more correct digit. Zero counts as 1e-16.
static double log_error(double estimate, double exact) {
  const double error = fabs(estimate - exact);
  return av_log(error > 1e-16 ? error : 1e-16) / av_log(10.0);
}

// Take `steps` steps of size h with both methods side by side. Put where each ends in ends[0] and ends[1].
static void solve(const Equation *f, double h, int steps, AvPlane *plane, AvPlot *chart, AvTracer *t, double ends[2]) {
  double by_euler = f->y0;
  double by_rk4 = f->y0;
  av_plane_path(plane, "Euler path", ((double[]){f->t0, by_euler}), 1, false, "rejected");
  av_plane_path(plane, "RK4 path", ((double[]){f->t0, by_rk4}), 1, false, "path");
  for (int step = 1; step <= steps; step++) {
    const double start = f->t0 + (step - 1) * h;  // from t0 each time, so that rounding does not pile up
    by_euler = euler_step(f, start, by_euler, h);
    av_plane_extend(plane, "Euler path", start + h, by_euler);
    by_rk4 = rk4_step(f, start, by_rk4, h, plane);
    av_plane_extend(plane, "RK4 path", start + h, by_rk4);
    const double exact = exact_at(f, f->t0 + step * h);
    av_set(t, "t", av_real(f->t0 + step * h));
    av_set(t, "Euler", av_real(by_euler));
    av_set(t, "RK4", av_real(by_rk4));
    av_set(t, "exact", av_real(exact));
    av_plot_add(chart, "Euler", f->t0 + step * h, log_error(by_euler, exact));
    av_plot_add(chart, "RK4", f->t0 + step * h, log_error(by_rk4, exact));
  }
  const char *names[] = {"slope k1", "slope k2", "slope k3", "slope k4"};
  for (int k = 0; k < 4; k++) {
    av_plane_path(plane, names[k], NULL, 0, false, NULL);
  }
  ends[0] = by_euler;
  ends[1] = by_rk4;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "rejected", "Euler");
  av_legend(t, "path", "RK4");
  av_legend(t, "active", "RK4's four slopes");
  const Equation f = {av_get_str(input, "equation"), av_get_real(input, "rate"), av_get_real(input, "t0"),
                      av_get_real(input, "y0")};
  const double h = av_get_real(input, "step");
  const int steps = (int)av_get_int(input, "steps");
  AvPlane *plane = av_plane(t, "solution", av_get(input, "plane"));
  enum { SAMPLES = 64 };
  double *curve = AV_NEW(double, 2 * (SAMPLES + 1));
  for (int k = 0; k <= SAMPLES; k++) {
    const double time = f.t0 + steps * h * k / SAMPLES;
    curve[2 * k] = time;
    curve[2 * k + 1] = exact_at(&f, time);
  }
  av_plane_path(plane, "exact solution", curve, SAMPLES + 1, false, NULL);
  AvPlot *chart = av_plot(t, "errors", ((const char *[]){"Euler", "RK4"}), 2, "t", "log10 error");
  double ends[2];
  solve(&f, h, steps, plane, chart, t, ends);
}

ALGOVIZ_TOPIC("mathematics/runge-kutta", run);
