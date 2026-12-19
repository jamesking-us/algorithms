// k-fold cross-validation: estimate how well a model will do on new data, using only the data you have.
//
// The points are dealt into k folds. Each fold in turn is held out: the model is fitted to the other k - 1 folds and
// its error measured on the fold it never saw. The k errors are averaged. Here this chooses a polynomial's degree,
// and the choice is then checked against points held back from the start. A second mode shows leakage: choosing
// features with all the data before splitting it lets the held-out folds influence the model they are meant to test.
#include <math.h>

#include "algoviz/topic.h"

static const double RIDGE = 1e-6;  // added to the diagonal so a fit with fewer points than coefficients still has one answer
enum { CURVE = 41 };               // a fitted curve is drawn through this many points

// A list of point numbers.
typedef struct {
  int *items;
  int n;
} Members;

static Members range_of(int from, int to) {
  Members members = {AV_NEW(int, to - from > 0 ? to - from : 1), 0};
  for (int k = from; k < to; k++) members.items[members.n++] = k;
  return members;
}

// Gaussian elimination with partial pivoting (the first of equal pivots wins).
static double *solve(double *const *matrix, const double *right, int n) {
  double **a = AV_NEW(double *, n);
  for (int r = 0; r < n; r++) {
    a[r] = AV_NEW(double, n + 1);
    for (int c = 0; c < n; c++) a[r][c] = matrix[r][c];
    a[r][n] = right[r];
  }
  for (int col = 0; col < n; col++) {
    int pivot = col;
    for (int r = col + 1; r < n; r++) {
      if (fabs(a[r][col]) > fabs(a[pivot][col])) pivot = r;
    }
    double *swap = a[col];
    a[col] = a[pivot];
    a[pivot] = swap;
    for (int r = col + 1; r < n; r++) {
      const double factor = a[r][col] / a[col][col];
      for (int c = col; c <= n; c++) a[r][c] -= factor * a[col][c];
    }
  }
  double *solution = AV_NEW(double, n);
  for (int r = n; r-- > 0;) {
    double total = a[r][n];
    for (int c = r + 1; c < n; c++) total -= a[r][c] * solution[c];
    solution[r] = total / a[r][r];
  }
  return solution;
}

// The coefficients minimising the squared error, from the normal equations (XᵀX + ridge·I) w = Xᵀy.
static double *least_squares(double *const *rows, const double *targets, int count, int size) {
  double **matrix = AV_NEW(double *, size);
  for (int i = 0; i < size; i++) matrix[i] = AV_NEW(double, size);
  double *right = AV_NEW(double, size);
  for (int k = 0; k < count; k++) {
    for (int i = 0; i < size; i++) {
      right[i] += rows[k][i] * targets[k];
      for (int j = 0; j < size; j++) matrix[i][j] += rows[k][i] * rows[k][j];
    }
  }
  for (int i = 0; i < size; i++) matrix[i][i] += RIDGE;
  return solve(matrix, right, size);
}

static double *powers(double x, int degree) {
  double *row = AV_NEW(double, degree + 1);
  row[0] = 1.0;
  for (int d = 0; d < degree; d++) row[d + 1] = row[d] * x;
  return row;
}

// Horner's rule.
static double evaluate(const double *coefficients, int size, double x) {
  double total = 0.0;
  for (int k = size; k-- > 0;) total = total * x + coefficients[k];
  return total;
}

static double square_error(const double *coefficients, int size, const double *xs, const double *ys,
                           Members members) {
  double total = 0.0;
  for (int m = 0; m < members.n; m++) {
    const int k = members.items[m];
    const double miss = evaluate(coefficients, size, xs[k]) - ys[k];
    total += miss * miss;
  }
  return total / (double)members.n;
}

static double *fit(const double *xs, const double *ys, Members members, int degree) {
  double **rows = AV_NEW(double *, members.n > 0 ? members.n : 1);
  double *targets = AV_NEW(double, members.n > 0 ? members.n : 1);
  for (int m = 0; m < members.n; m++) {
    const int k = members.items[m];
    rows[m] = powers(xs[k], degree);
    targets[m] = ys[k];
  }
  return least_squares(rows, targets, members.n, degree + 1);
}

// Shuffle the points, then deal them round the folds like cards: fold[k] is point k's fold.
static int *deal(AvPrng *prng, int count, int folds) {
  int *order = AV_NEW(int, count);
  for (int k = 0; k < count; k++) order[k] = k;
  av_prng_shuffle(prng, order, count);
  int *fold = AV_NEW(int, count);
  for (int position = 0; position < count; position++) fold[order[position]] = position % folds;
  return fold;
}

// The fitted polynomial across the plane, clipped to its height so a wild fit stays on the picture.
static double *curve(const double *coefficients, int size, const AvPlane *plane) {
  double *line = AV_NEW(double, 2 * CURVE);
  for (int s = 0; s < CURVE; s++) {
    const double x = av_plane_x_min(plane) + (av_plane_x_max(plane) - av_plane_x_min(plane)) * s / (CURVE - 1);
    const double y = evaluate(coefficients, size, x);
    line[2 * s] = x;
    line[2 * s + 1] =
        y < av_plane_y_min(plane) ? av_plane_y_min(plane) : (y > av_plane_y_max(plane) ? av_plane_y_max(plane) : y);
  }
  return line;
}

static Members members_of(Members training, const int *fold, int f, bool inside) {
  Members members = {AV_NEW(int, training.n > 0 ? training.n : 1), 0};
  for (int m = 0; m < training.n; m++) {
    const int k = training.items[m];
    if ((fold[k] == f) == inside) members.items[members.n++] = k;
  }
  return members;
}

static void choose_degree(const AvJson *input, AvTracer *t) {
  AvPrng prng = av_prng((uint64_t)av_get_int(input, "seed"));
  const int count = (int)av_get_int(input, "points");
  const int test_count = (int)av_get_int(input, "test");
  const double noise = av_get_real(input, "noise");
  double *xs = AV_NEW(double, count + test_count);
  double *ys = AV_NEW(double, count + test_count);
  for (int n = 0; n < count + test_count; n++) {
    const double x = av_prng_next_double(&prng) * 2.0 - 1.0;
    xs[n] = x;
    const double wobble = av_prng_next_gaussian(&prng);
    ys[n] = av_sin(3.0 * x) + noise * wobble;
  }
  const Members training = range_of(0, count);
  const Members test = range_of(count, count + test_count);
  const int folds = (int)av_get_int(input, "folds");
  const int repeats = (int)av_get_int(input, "repeats");
  const int degrees = (int)av_get_int(input, "degrees");
  const bool detailed = repeats == 1 && folds <= 5;
  av_legend(t, "active", "Held-out fold");
  av_legend(t, "done", "Chosen degree");
  av_legend(t, "target", "Lowest test error");

  AvPlane *plane = av_plane(t, "data", av_get(input, "plane"));
  int *dots = AV_NEW(int, count > 0 ? count : 1);
  for (int m = 0; m < training.n; m++) {
    const int k = training.items[m];
    dots[k] = av_plane_add(plane, xs[k], ys[k]);
  }
  for (int m = 0; m < test.n; m++) {
    const int k = test.items[m];
    const int point = av_plane_add_labelled(plane, xs[k], ys[k], NULL, "diamond");
    av_plane_mark(plane, point, "visited");
  }
  int **shuffles = AV_NEW(int *, repeats);
  for (int r = 0; r < repeats; r++) shuffles[r] = deal(&prng, count, folds);
  for (int m = 0; m < training.n; m++) {
    const int k = training.items[m];
    av_plane_group(plane, dots[k], shuffles[0][k]);
  }
  const char **rows = AV_NEW(const char *, degrees + 1);
  for (int d = 0; d <= degrees; d++) rows[d] = av_format("degree %d", d);
  static const char *const error_columns[] = {"training", "validation", "test"};
  AvGrid *table = av_table(t, "errors", rows, degrees + 1, error_columns, 3);
  const char **names = AV_NEW(const char *, 2 + repeats);
  names[0] = "training";
  names[1] = "test";
  for (int r = 0; r < repeats; r++) names[2 + r] = repeats > 1 ? av_format("validation %d", r + 1) : "validation";
  AvPlot *chart =
      av_plot_with(t, "mean squared error", names, 2 + repeats, "degree", "mean squared error", ((AvPlotOptions){.log_y = true}));
  av_set(t, "folds", av_int(folds));

  double *validation = AV_NEW(double, degrees + 1);
  double *test_errors = AV_NEW(double, degrees + 1);
  for (int degree = 0; degree <= degrees; degree++) {
    const double *everything = fit(xs, ys, training, degree);
    av_plane_path(plane, "fit on all points", curve(everything, degree + 1, plane), CURVE, false, "path");
    double total = 0.0;
    for (int r = 0; r < repeats; r++) {
      double fold_total = 0.0;
      for (int f = 0; f < folds; f++) {
        const Members held = members_of(training, shuffles[r], f, true);
        const Members kept = members_of(training, shuffles[r], f, false);
        const double *coefficients = fit(xs, ys, kept, degree);
        const double error = square_error(coefficients, degree + 1, xs, ys, held);
        fold_total += error;
        if (detailed) {
          int *held_dots = AV_NEW(int, held.n > 0 ? held.n : 1);
          for (int m = 0; m < held.n; m++) held_dots[m] = dots[held.items[m]];
          av_plane_mark_all(plane, held_dots, held.n, "active");
          av_plane_path(plane, "fit without the fold", curve(coefficients, degree + 1, plane), CURVE, false,
                        "frontier");
          av_set(t, "fold error", av_real(error));
          av_plane_mark_all(plane, held_dots, held.n, "idle");
        }
      }
      av_plot_add(chart, names[2 + r], degree, fold_total / folds);
      total += fold_total / folds;
    }
    validation[degree] = total / repeats;
    test_errors[degree] = square_error(everything, degree + 1, xs, ys, test);
    const double training_error = square_error(everything, degree + 1, xs, ys, training);
    av_grid_set_real(table, degree, 0, training_error);
    av_grid_set_real(table, degree, 1, validation[degree]);
    av_grid_set_real(table, degree, 2, test_errors[degree]);
    av_plot_add(chart, "training", degree, training_error);
    av_plot_add(chart, "test", degree, test_errors[degree]);
  }

  int chosen = 0;
  int best = 0;
  for (int degree = 1; degree <= degrees; degree++) {
    if (validation[degree] < validation[chosen]) chosen = degree;
    if (test_errors[degree] < test_errors[best]) best = degree;
  }
  av_grid_mark(table, chosen, 1, "done");
  av_grid_mark(table, best, 2, "target");
  av_plane_path(plane, "fit on all points", curve(fit(xs, ys, training, chosen), chosen + 1, plane), CURVE, false,
                "path");
  av_set(t, "chosen degree", av_int(chosen));
  const int held_back = test.n;
  if (chosen == best) {
    av_notef(t,
             "Cross-validation picks degree %d, which is also the degree with the lowest error on the %d held-back "
             "points",
             chosen, held_back);
  } else {
    av_notef(t, "Cross-validation picks degree %d; on the %d held-back points degree %d would have done best", chosen,
             held_back, best);
  }
  if (folds == count) {
    av_note(t,
            "Leave-one-out: every model is fitted to all points but one, so the estimate is nearly free of the "
            "pessimism of smaller training sets, and no shuffle can change it");
  } else if (repeats > 1) {
    av_notef(t,
             "With %d folds each model sees only %d of the %d points, and each shuffle of the same points gives a "
             "different validation curve",
             folds, count - count / folds, count);
  }
}

// Newton's method for the square root: the same steps in every language.
static double square_root(double x) {
  if (x <= 0.0) return 0.0;
  double guess = x > 1.0 ? x : 1.0;
  for (int n = 0; n < 80; n++) {
    const double better = 0.5 * (guess + x / guess);
    if (better >= guess) break;
    guess = better;
  }
  return guess;
}

// Pearson's correlation over the listed rows.
static double correlation(const double *xs, const double *ys, Members members) {
  double mean_x = 0.0;
  double mean_y = 0.0;
  for (int m = 0; m < members.n; m++) {
    mean_x += xs[members.items[m]];
    mean_y += ys[members.items[m]];
  }
  mean_x /= (double)members.n;
  mean_y /= (double)members.n;
  double cross = 0.0;
  double square_x = 0.0;
  double square_y = 0.0;
  for (int m = 0; m < members.n; m++) {
    const double dx = xs[members.items[m]] - mean_x;
    const double dy = ys[members.items[m]] - mean_y;
    cross += dx * dy;
    square_x += dx * dx;
    square_y += dy * dy;
  }
  const double spread = square_root(square_x * square_y);
  return spread > 0.0 ? cross / spread : 0.0;
}

static int ascending(const void *a, const void *b) {
  const int x = *(const int *)a;
  const int y = *(const int *)b;
  return x < y ? -1 : (x > y ? 1 : 0);
}

// The `count` features most correlated with the target over these rows (by size; the first on a tie). Each
// feature's correlation is written into the table and the chosen ones are marked.
static Members strongest(double *const *columns, int width, const double *ys, Members members, int count,
                         AvGrid *table, int column) {
  double *scores = AV_NEW(double, width);
  for (int j = 0; j < width; j++) {
    const double r = correlation(columns[j], ys, members);
    av_grid_set_real(table, j, column, r);
    scores[j] = r * r;
  }
  Members chosen = {AV_NEW(int, count > 0 ? count : 1), 0};
  for (int n = 0; n < count; n++) {
    int best = -1;
    for (int j = 0; j < width; j++) {
      bool taken = false;
      for (int c = 0; c < chosen.n; c++) {
        if (chosen.items[c] == j) taken = true;
      }
      if (!taken && (best < 0 || scores[j] > scores[best])) best = j;
    }
    chosen.items[chosen.n++] = best;
    av_grid_mark(table, best, column, "target");
  }
  av_sort(chosen.items, chosen.n, sizeof(int), ascending);
  return chosen;
}

// Fit y = w0 + Σ w_j·feature_j on fit_rows by least squares; the mean squared error on test_rows.
static double regression_error(double *const *columns, const double *ys, Members chosen, Members fit_rows,
                               Members test_rows) {
  double **rows = AV_NEW(double *, fit_rows.n > 0 ? fit_rows.n : 1);
  double *targets = AV_NEW(double, fit_rows.n > 0 ? fit_rows.n : 1);
  for (int m = 0; m < fit_rows.n; m++) {
    const int k = fit_rows.items[m];
    double *row = AV_NEW(double, chosen.n + 1);
    row[0] = 1.0;
    for (int c = 0; c < chosen.n; c++) row[c + 1] = columns[chosen.items[c]][k];
    rows[m] = row;
    targets[m] = ys[k];
  }
  const double *weights = least_squares(rows, targets, fit_rows.n, chosen.n + 1);
  double total = 0.0;
  for (int m = 0; m < test_rows.n; m++) {
    const int k = test_rows.items[m];
    double guess = weights[0];
    for (int c = 0; c < chosen.n; c++) guess += weights[c + 1] * columns[chosen.items[c]][k];
    const double miss = guess - ys[k];
    total += miss * miss;
  }
  return total / (double)test_rows.n;
}

// Pure noise: no feature has anything to do with the target. Any skill an estimate reports is imagined.
static void leak(const AvJson *input, AvTracer *t) {
  AvPrng prng = av_prng((uint64_t)av_get_int(input, "seed"));
  const int count = (int)av_get_int(input, "points");
  const int total = count + (int)av_get_int(input, "test");
  const int width = (int)av_get_int(input, "features");
  double **columns = AV_NEW(double *, width);
  for (int j = 0; j < width; j++) {
    columns[j] = AV_NEW(double, total);
    for (int k = 0; k < total; k++) columns[j][k] = av_prng_next_gaussian(&prng);
  }
  double *ys = AV_NEW(double, total);
  for (int k = 0; k < total; k++) ys[k] = av_prng_next_gaussian(&prng);
  const Members training = range_of(0, count);
  const Members test = range_of(count, total);
  const int folds = (int)av_get_int(input, "folds");
  const int select = (int)av_get_int(input, "select");
  const int *fold = deal(&prng, count, folds);
  av_legend(t, "target", "Selected feature");
  av_legend(t, "rejected", "Optimistic estimate");

  const char **features = AV_NEW(const char *, width);
  for (int j = 0; j < width; j++) features[j] = av_format("x%d", j + 1);
  const char **subsets = AV_NEW(const char *, folds + 1);
  subsets[0] = "all points";
  for (int f = 0; f < folds; f++) subsets[f + 1] = av_format("without fold %d", f + 1);
  AvGrid *table = av_table(t, "correlation with y", features, width, subsets, folds + 1);
  static const char *const estimate_rows[] = {"leaky CV", "honest CV", "new points", "guess the mean"};
  static const char *const estimate_columns[] = {"mean squared error"};
  AvGrid *estimates = av_table(t, "estimates", estimate_rows, 4, estimate_columns, 1);
  static const char *const fold_series[] = {"leaky", "honest"};
  AvPlot *chart = av_plot(t, "error per fold", fold_series, 2, "fold", "mean squared error");
  av_notef(t, "%d features of pure noise and a target of pure noise: no model can beat guessing the mean on new points",
           width);

  // Leaky: choose the features with every point, then cross-validate only the fitting.
  const Members leaked = strongest(columns, width, ys, training, select, table, 0);
  av_notef(t, "Choose the %d features most correlated with y over all %d points, before any split", select, count);
  double leaky_total = 0.0;
  double honest_total = 0.0;
  for (int f = 0; f < folds; f++) {
    const Members held = members_of(training, fold, f, true);
    const Members kept = members_of(training, fold, f, false);
    const double leaky = regression_error(columns, ys, leaked, kept, held);
    av_plot_add(chart, "leaky", f + 1, leaky);
    leaky_total += leaky;
    // Honest: the choice of features is part of the model, so it is made again without the held-out fold.
    const Members own = strongest(columns, width, ys, kept, select, table, f + 1);
    const double honest = regression_error(columns, ys, own, kept, held);
    av_plot_add(chart, "honest", f + 1, honest);
    honest_total += honest;
  }
  av_grid_set_real(estimates, 0, 0, leaky_total / folds);
  av_grid_set_real(estimates, 1, 0, honest_total / folds);
  av_grid_set_real(estimates, 2, 0, regression_error(columns, ys, leaked, training, test));
  double mean = 0.0;
  for (int m = 0; m < training.n; m++) mean += ys[training.items[m]];
  mean /= count;
  double guess = 0.0;
  for (int m = 0; m < test.n; m++) {
    const int k = test.items[m];
    guess += (ys[k] - mean) * (ys[k] - mean);
  }
  av_grid_set_real(estimates, 3, 0, guess / (double)test.n);
  if (leaky_total < honest_total) {
    av_grid_mark(estimates, 0, 0, "rejected");
    av_note(t,
            "The leaky estimate is lower than the honest one: the held-out folds helped choose the features, so they "
            "were never really held out");
  } else {
    av_note(t,
            "Here the leaky estimate happens not to be lower: the leak is a bias on average, not a guarantee in every "
            "draw");
  }
}

static void run(const AvJson *input, AvTracer *t) {
  if (strcmp(av_get_str(input, "mode"), "selection") == 0) {
    leak(input, t);
  } else {
    choose_degree(input, t);
  }
}

ALGOVIZ_TOPIC("machine-learning/cross-validation", run);
