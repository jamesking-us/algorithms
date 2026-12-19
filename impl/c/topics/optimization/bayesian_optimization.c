// Bayesian optimization: look for the highest point of a function that is expensive to evaluate. Fit a
// Gaussian process to the points tried so far, which gives a mean and an uncertainty everywhere; evaluate
// next where mean plus a multiple of the uncertainty is highest; repeat.
#include "algoviz/topic.h"

// An n by n matrix, row by row.
typedef struct {
  int n;
  double *v;
} Matrix;

static double *at(const Matrix *m, int i, int j) { return &m->v[i * m->n + j]; }

typedef struct {
  double centre, width, height;
} Bump;

typedef struct {
  const Bump *items;
  int count;
} Bumps;

// Newton's method, written out so that every language computes the same digits: start above the root and
// step down until the steps stop getting smaller.
static double square_root(double x) {
  if (x <= 0.0) {
    return 0.0;
  }
  double root = x > 1.0 ? x : 1.0;
  while (true) {
    const double closer = 0.5 * (root + x / root);
    if (closer >= root) {
      return root;
    }
    root = closer;
  }
}

// The function being optimised: a sum of bell-shaped bumps, each given as centre, width and height.
static double objective(const Bumps *bumps, double x) {
  double total = 0.0;
  for (int k = 0; k < bumps->count; k++) {
    const Bump *bump = &bumps->items[k];
    const double z = (x - bump->centre) / bump->width;
    total += bump->height * av_exp(-z * z);
  }
  return total;
}

// How strongly the values at two points are expected to agree: signal^2 when they coincide, falling off
// with distance on the scale of `length`.
static double kernel(double a, double b, double length, double signal) {
  const double d = (a - b) / length;
  return signal * signal * av_exp(-0.5 * d * d);
}

// The lower triangle L with L times its transpose equal to a symmetric positive definite matrix.
static Matrix cholesky(const Matrix *matrix) {
  const int n = matrix->n;
  Matrix lower = {n, AV_NEW(double, n * n)};
  for (int i = 0; i < n; i++) {
    for (int j = 0; j <= i; j++) {
      double total = *at(matrix, i, j);
      for (int k = 0; k < j; k++) {
        total -= *at(&lower, i, k) * *at(&lower, j, k);
      }
      if (i == j) {
        *at(&lower, i, j) = square_root(total);
      } else {
        *at(&lower, i, j) = total / *at(&lower, j, j);
      }
    }
  }
  return lower;
}

// Solve L y = b from the top row down.
static double *solve_lower(const Matrix *lower, const double *b) {
  const int n = lower->n;
  double *y = AV_NEW(double, n);
  for (int i = 0; i < n; i++) {
    double total = b[i];
    for (int k = 0; k < i; k++) {
      total -= *at(lower, i, k) * y[k];
    }
    y[i] = total / *at(lower, i, i);
  }
  return y;
}

// Solve L^T x = y from the bottom row up.
static double *solve_upper(const Matrix *lower, const double *y) {
  const int n = lower->n;
  double *x = AV_NEW(double, n);
  for (int i = n - 1; i >= 0; i--) {
    double total = y[i];
    for (int k = i + 1; k < n; k++) {
      total -= *at(lower, k, i) * x[k];
    }
    x[i] = total / *at(lower, i, i);
  }
  return x;
}

// A Gaussian process fitted to the evaluations so far: a cheap stand-in for the expensive function that
// says, for any x, what the value probably is and how unsure that guess is.
typedef struct {
  const double *xs;
  int n;
  double length, signal;
  Matrix lower;
  double *weights;
} Surrogate;

static Surrogate surrogate_fit(const double *xs, const double *ys, int n, double length, double signal, double jitter) {
  Surrogate s = {xs, n, length, signal, {0, NULL}, NULL};
  Matrix matrix = {n, AV_NEW(double, n * n)};
  for (int i = 0; i < n; i++) {
    for (int j = 0; j < n; j++) {
      *at(&matrix, i, j) = kernel(xs[i], xs[j], length, signal);
    }
  }
  for (int i = 0; i < n; i++) {
    *at(&matrix, i, i) += jitter;  // keeps the matrix safely positive definite
  }
  s.lower = cholesky(&matrix);
  s.weights = solve_upper(&s.lower, solve_lower(&s.lower, ys));  // K^-1 y
  return s;
}

// The mean and the standard deviation of the value at x, given the evaluations.
static void predict(const Surrogate *s, double x, double *mean_out, double *deviation_out) {
  double *near = AV_NEW(double, s->n);
  for (int i = 0; i < s->n; i++) {
    near[i] = kernel(x, s->xs[i], s->length, s->signal);
  }
  double mean = 0.0;
  for (int i = 0; i < s->n; i++) {
    mean += near[i] * s->weights[i];
  }
  const double *v = solve_lower(&s->lower, near);
  double variance = s->signal * s->signal;
  for (int i = 0; i < s->n; i++) {
    variance -= v[i] * v[i];
  }
  *mean_out = mean;
  *deviation_out = square_root(variance);
}

// A number to two decimal places.
static const char *two_places(double value) {
  const int hundredths = value >= 0.0 ? (int)(value * 100.0 + 0.5) : (int)(-value * 100.0 + 0.5);
  const char *sign = value < 0.0 && hundredths > 0 ? "-" : "";
  return av_format("%s%d.%d%d", sign, hundredths / 100, hundredths / 10 % 10, hundredths % 10);
}

// The evaluations paid for so far, and the best of them.
typedef struct {
  const Bumps *bumps;
  const double *candidates;
  AvPlane *plane;
  AvTracer *t;
  AvPlot *chart;
  bool *tried;
  AvReals xs;
  AvReals ys;
  int best_point;
  double best_x;
  double best_y;
} Search;

static void search_init(Search *s, const Bumps *bumps, const double *candidates, int grid, AvPlane *plane,
                        AvTracer *t) {
  const char *series[] = {"best value found"};
  *s = (Search){bumps, candidates, plane, t, NULL, AV_NEW(bool, grid), {0}, {0}, -1, 0.0, 0.0};
  s->chart = av_plot(t, "progress", series, 1, "evaluations", "value");
}

// Pay for one evaluation of the function, at candidate k.
static void evaluate(Search *s, int k) {
  const double value = objective(s->bumps, s->candidates[k]);
  s->tried[k] = true;
  av_push(&s->xs, s->candidates[k]);
  av_push(&s->ys, value);
  const int point = av_plane_add(s->plane, s->candidates[k], value);
  av_plane_probe(s->plane, point);
  av_plane_mark(s->plane, point, "done");
  if (s->best_point == -1 || value > s->best_y) {
    if (s->best_point != -1) {
      av_plane_mark(s->plane, s->best_point, "done");
    }
    av_plane_mark(s->plane, point, "target");
    s->best_point = point;
    s->best_x = s->candidates[k];
    s->best_y = value;
  }
  av_set(s->t, "evaluations", av_int(s->xs.len));
  av_plot_add(s->chart, "best value found", s->xs.len, s->best_y);
}

typedef struct {
  double x, y;
  int evaluations;
} Found;

// Evaluate the candidates in `start_at`, then choose each next one by the upper confidence bound, up to
// `evaluations` in all. Candidates are `grid` evenly spaced values of x across the plane. Returns the best
// x found, its value and the number of evaluations made.
static Found optimize(const Bumps *bumps, const int *start_at, int starts, int grid, int evaluations, double length,
                      double signal, double jitter, double exploration, AvPlane *plane, AvTracer *t) {
  double *candidates = AV_NEW(double, grid);
  double *hidden = AV_NEW(double, 2 * grid);
  for (int k = 0; k < grid; k++) {
    candidates[k] = av_plane_x_min(plane) + (av_plane_x_max(plane) - av_plane_x_min(plane)) * k / (grid - 1);
    hidden[2 * k] = candidates[k];
    hidden[2 * k + 1] = objective(bumps, candidates[k]);
  }
  av_plane_path(plane, "hidden function", hidden, grid, false, "rejected");
  Search search;
  search_init(&search, bumps, candidates, grid, plane, t);
  for (int k = 0; k < starts; k++) {
    evaluate(&search, start_at[k]);
  }
  double *mean_line = AV_NEW(double, 2 * grid);
  double *upper_line = AV_NEW(double, 2 * grid);
  double *lower_line = AV_NEW(double, 2 * grid);
  while (search.xs.len < evaluations && search.xs.len < grid) {
    const Surrogate surrogate = surrogate_fit(search.xs.items, search.ys.items, search.xs.len, length, signal, jitter);
    int choice = -1;
    double choice_bound = 0.0;
    for (int k = 0; k < grid; k++) {
      double mean, deviation;
      predict(&surrogate, candidates[k], &mean, &deviation);
      const double bound = mean + exploration * deviation;
      mean_line[2 * k] = candidates[k];
      mean_line[2 * k + 1] = mean;
      upper_line[2 * k] = candidates[k];
      upper_line[2 * k + 1] = bound;
      lower_line[2 * k] = candidates[k];
      lower_line[2 * k + 1] = mean - exploration * deviation;
      if (!search.tried[k] && (choice == -1 || bound > choice_bound)) {
        choice = k;
        choice_bound = bound;
      }
    }
    av_plane_path(plane, "mean", mean_line, grid, false, "path");
    av_plane_path(plane, "upper bound", upper_line, grid, false, "visited");
    av_plane_path(plane, "lower bound", lower_line, grid, false, "visited");
    evaluate(&search, choice);
  }
  return (Found){search.best_x, search.best_y, search.xs.len};
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "rejected", "Hidden function");
  av_legend(t, "path", "Surrogate mean");
  av_legend(t, "visited", "Mean plus and minus the weighted uncertainty");
  av_legend(t, "done", "Evaluated");
  av_legend(t, "target", "Best so far");
  AvPlane *plane = av_plane(t, "search", av_get(input, "plane"));
  const AvJson *given = av_get(input, "bumps");
  Bump *items = AV_NEW(Bump, av_len(given));
  for (int k = 0; k < av_len(given); k++) {
    const AvJson *bump = av_at(given, k);
    items[k] = (Bump){av_at_real(bump, 0), av_at_real(bump, 1), av_at_real(bump, 2)};
  }
  const Bumps bumps = {items, av_len(given)};
  const AvJson *starts = av_get(input, "start_at");
  const int *start_at = av_as_ints(starts);
  const int grid = (int)av_get_int(input, "grid");
  const Found found = optimize(&bumps, start_at, av_len(starts), grid, (int)av_get_int(input, "evaluations"),
                               av_get_real(input, "length"), av_get_real(input, "signal"), av_get_real(input, "jitter"),
                               av_get_real(input, "exploration"), plane, t);
  // For the note only: the true best candidate, by evaluating all of them, which the search cannot afford.
  double top_x = av_plane_x_min(plane);
  double top_y = objective(&bumps, top_x);
  for (int k = 1; k < grid; k++) {
    const double x = av_plane_x_min(plane) + (av_plane_x_max(plane) - av_plane_x_min(plane)) * k / (grid - 1);
    if (objective(&bumps, x) > top_y) {
      top_x = x;
      top_y = objective(&bumps, x);
    }
  }
  av_notef(t, "Best found in %d evaluations: f(%s) = %s. The highest of all %d candidates is f(%s) = %s",
           found.evaluations, two_places(found.x), two_places(found.y), grid, two_places(top_x), two_places(top_y));
}

ALGOVIZ_TOPIC("optimization/bayesian-optimization", run);
