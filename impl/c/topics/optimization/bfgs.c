// BFGS: a quasi-Newton method that learns the curvature of the function from its own steps.
//
// Keep a matrix H that stands in for the inverse of the Hessian, starting from the identity.
// Each iteration steps along p = −H·g with a backtracking line search, and then corrects H so
// that it maps the change in gradient y back to the step s just taken (H·y = s). No second
// derivative is ever computed, yet near the minimum the steps become Newton steps.
#include "algoviz/topic.h"

#define LN10 2.302585092994046
#define ARMIJO 1e-4  // the share of the predicted drop a step must achieve
enum { MAX_HALVINGS = 40 };

typedef struct {
  double v[2];
} Vec;

typedef struct {
  double m[2][2];
} Mat;

// A surface is [valley, bend]: f = (x − 1)² + valley·(y − bend·x²)².
// With bend 1 and valley 100 it is Rosenbrock's banana; with bend 0 a stretched bowl.
typedef struct {
  double valley, bend;
} Surface;

// The function to minimise. Its minimum is 0, at (1, bend).
static double value(const Surface *s, double x, double y) {
  const double r = y - s->bend * x * x;
  return (x - 1.0) * (x - 1.0) + s->valley * r * r;
}

// What the picture shows: log(1 + f).
static double field(void *context, double x, double y) { return av_log(1.0 + value(context, x, y)); }

static Vec gradient(const Surface *s, double x, double y) {
  const double r = y - s->bend * x * x;
  return (Vec){{2.0 * (x - 1.0) - 4.0 * s->valley * s->bend * x * r, 2.0 * s->valley * r}};
}

// Halve the step length from 1 until f drops by at least a small share of what the slope promises.
static double line_search(const Surface *s, Vec x, Vec g, Vec p) {
  const double here = value(s, x.v[0], x.v[1]);
  const double slope = g.v[0] * p.v[0] + g.v[1] * p.v[1];  // negative along a downhill direction
  double alpha = 1.0;
  for (int k = 0; k < MAX_HALVINGS; k++) {
    if (value(s, x.v[0] + alpha * p.v[0], x.v[1] + alpha * p.v[1]) <= here + ARMIJO * alpha * slope) break;
    alpha = alpha / 2.0;
  }
  return alpha;
}

// log₁₀ of the length of the gradient, from its square.
static double slope_digits(Vec g) {
  double gg = g.v[0] * g.v[0] + g.v[1] * g.v[1];
  if (gg < 1e-32) gg = 1e-32;
  return av_log(gg) / (2.0 * LN10);
}

// The BFGS update of the inverse Hessian, in place: H ← (I − ρ·s·yᵀ)·H·(I − ρ·y·sᵀ) + ρ·s·sᵀ, ρ = 1 / (yᵀs).
//
// Written out for a symmetric H with v = H·y, this is
// H ← H + (yᵀs + yᵀv)·s·sᵀ / (yᵀs)² − (v·sᵀ + s·vᵀ) / (yᵀs).
// It is skipped, returning false, when yᵀs is not positive: the update would spoil H.
static bool update(Mat *h, Vec s, Vec y) {
  const double sy = s.v[0] * y.v[0] + s.v[1] * y.v[1];
  if (sy <= 0.0) return false;
  const Vec v = {{h->m[0][0] * y.v[0] + h->m[0][1] * y.v[1], h->m[1][0] * y.v[0] + h->m[1][1] * y.v[1]}};
  const double yv = y.v[0] * v.v[0] + y.v[1] * v.v[1];
  const double grow = (sy + yv) / (sy * sy);
  for (int i = 0; i < 2; i++) {
    for (int j = 0; j < 2; j++) {
      h->m[i][j] = h->m[i][j] + grow * s.v[i] * s.v[j] - (v.v[i] * s.v[j] + s.v[i] * v.v[j]) / sy;
    }
  }
  return true;
}

static void show_h(AvGrid *table, const Mat *h) {
  for (int i = 0; i < 2; i++) {
    for (int j = 0; j < 2; j++) av_grid_set_real(table, i, j, h->m[i][j]);
  }
}

// BFGS and steepest descent (with the same line search) from one start, a step each in turn.
static void race(AvPlane *plane, AvGrid *table, AvPlot *chart, AvTracer *t, const Surface *s, Vec start,
                 double tolerance, int max_steps) {
  const double limit = tolerance * tolerance;
  Vec x = start;
  Vec g = gradient(s, x.v[0], x.v[1]);
  Mat h = {{{1.0, 0.0}, {0.0, 1.0}}};
  const int bfgs = av_plane_add_labelled(plane, x.v[0], x.v[1], "BFGS", "dot");
  av_plane_path(plane, "BFGS trail", ((double[]){x.v[0], x.v[1]}), 1, false, "path");
  av_plot_add(chart, "BFGS", 0, slope_digits(g));
  show_h(table, &h);

  Vec sd = start;
  Vec sd_g = g;
  const int descent = av_plane_add_labelled(plane, sd.v[0], sd.v[1], "steepest descent", "dot");
  av_plane_path(plane, "descent trail", ((double[]){sd.v[0], sd.v[1]}), 1, false, "visited");
  av_plot_add(chart, "steepest descent", 0, slope_digits(sd_g));

  bool bfgs_running = g.v[0] * g.v[0] + g.v[1] * g.v[1] >= limit;
  bool descent_running = bfgs_running;
  for (int step = 1; step <= max_steps; step++) {
    if (!bfgs_running && !descent_running) break;
    if (bfgs_running) {
      const Vec p = {{-(h.m[0][0] * g.v[0] + h.m[0][1] * g.v[1]), -(h.m[1][0] * g.v[0] + h.m[1][1] * g.v[1])}};
      const double alpha = line_search(s, x, g, p);
      const Vec step_s = {{alpha * p.v[0], alpha * p.v[1]}};
      x = (Vec){{x.v[0] + step_s.v[0], x.v[1] + step_s.v[1]}};
      const Vec new_g = gradient(s, x.v[0], x.v[1]);
      const Vec change_y = {{new_g.v[0] - g.v[0], new_g.v[1] - g.v[1]}};
      g = new_g;
      av_plane_move(plane, bfgs, x.v[0], x.v[1]);
      av_plane_extend(plane, "BFGS trail", x.v[0], x.v[1]);
      av_grid_set_real(table, 2, 0, step_s.v[0]);
      av_grid_set_real(table, 2, 1, step_s.v[1]);
      av_grid_set_real(table, 3, 0, change_y.v[0]);
      av_grid_set_real(table, 3, 1, change_y.v[1]);
      if (update(&h, step_s, change_y)) {
        show_h(table, &h);
      } else {
        av_note(t, "yᵀs is not positive: keep H as it is");
      }
      av_plot_add(chart, "BFGS", step, slope_digits(g));
      if (g.v[0] * g.v[0] + g.v[1] * g.v[1] < limit) {
        bfgs_running = false;
        av_plane_mark(plane, bfgs, "done");
        av_set(t, "BFGS stopped after", av_int(step));
      }
    }
    if (descent_running) {
      const Vec p = {{-sd_g.v[0], -sd_g.v[1]}};
      const double alpha = line_search(s, sd, sd_g, p);
      sd = (Vec){{sd.v[0] + alpha * p.v[0], sd.v[1] + alpha * p.v[1]}};
      sd_g = gradient(s, sd.v[0], sd.v[1]);
      av_plane_move(plane, descent, sd.v[0], sd.v[1]);
      av_plane_extend(plane, "descent trail", sd.v[0], sd.v[1]);
      av_plot_add(chart, "steepest descent", step, slope_digits(sd_g));
      if (sd_g.v[0] * sd_g.v[0] + sd_g.v[1] * sd_g.v[1] < limit) {
        descent_running = false;
        av_plane_mark(plane, descent, "done");
        av_set(t, "steepest descent stopped after", av_int(step));
      }
    }
  }

  if (bfgs_running || descent_running) av_notef(t, "Reached the steps limit, %d", max_steps);
}

static void run(const AvJson *input, AvTracer *t) {
  const Surface s = {av_at_real(av_get(input, "surface"), 0), av_at_real(av_get(input, "surface"), 1)};
  AvPlane *plane = av_plane(t, "landscape", av_get(input, "plane"));
  av_plane_field(plane, 41, 41, field, (void *)&s, false);
  const int answer = av_plane_add_labelled(plane, 1.0, s.bend, "minimum", "diamond");
  av_plane_mark(plane, answer, "target");
  av_legend(t, "path", "BFGS");
  av_legend(t, "visited", "Steepest descent");
  av_note(t, "The colours show log(1 + f); the diamond is the minimum");
  const char *rows[] = {"H row 1", "H row 2", "step s", "gradient change y"};
  const char *columns[] = {"x", "y"};
  AvGrid *table = av_table(t, "BFGS", rows, 4, columns, 2);
  const char *series[] = {"steepest descent", "BFGS"};
  AvPlot *chart = av_plot(t, "slope", series, 2, "step", "log₁₀ of the slope");
  race(plane, table, chart, t, &s, (Vec){{av_at_real(av_get(input, "start"), 0), av_at_real(av_get(input, "start"), 1)}},
       av_get_real(input, "tolerance"), (int)av_get_int(input, "max_steps"));
}

ALGOVIZ_TOPIC("optimization/bfgs", run);
