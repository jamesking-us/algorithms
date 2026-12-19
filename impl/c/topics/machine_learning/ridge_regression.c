// Ridge and lasso regression: least squares with a price on large coefficients, fitted for a range of prices.
#include <math.h>

#include "algoviz/topic.h"

enum { SAMPLES = 41 };

// 1, x, x², ..., x^degree: a polynomial in x is a linear model in these.
static double *features(double x, int degree) {
  double *row = AV_NEW(double, degree + 1);
  row[0] = 1.0;
  for (int d = 0; d < degree; d++) row[d + 1] = row[d] * x;
  return row;
}

// 10^exponent by repeated multiplication or division, the same way in every language.
static double power_of_ten(int exponent) {
  double value = 1.0;
  for (int k = 0; k < exponent; k++) value *= 10.0;
  for (int k = 0; k < -exponent; k++) value /= 10.0;
  return value;
}

// Solve a·w = b by Gaussian elimination with partial pivoting. `a` (n x n, row-major) and `b` are overwritten.
static double *solve(double *a, double *b, int n) {
  for (int col = 0; col < n; col++) {
    int pivot = col;
    for (int r = col + 1; r < n; r++) {
      if (fabs(a[r * n + col]) > fabs(a[pivot * n + col])) pivot = r;
    }
    for (int c = 0; c < n; c++) {
      const double held = a[col * n + c];
      a[col * n + c] = a[pivot * n + c];
      a[pivot * n + c] = held;
    }
    const double held = b[col];
    b[col] = b[pivot];
    b[pivot] = held;
    for (int r = col + 1; r < n; r++) {
      const double factor = a[r * n + col] / a[col * n + col];
      for (int c = col; c < n; c++) a[r * n + c] -= factor * a[col * n + c];
      b[r] -= factor * b[col];
    }
  }
  double *w = AV_NEW(double, n);
  for (int r = n - 1; r >= 0; r--) {
    double total = b[r];
    for (int c = r + 1; c < n; c++) total -= a[r * n + c] * w[c];
    w[r] = total / a[r * n + r];
  }
  return w;
}

// Minimise ½·Σ(y - w·row)² + ½·penalty·Σ w_j² (j ≥ 1) exactly, by solving (XᵀX + penalty·I')·w = Xᵀy.
// I' is the identity with a 0 for the intercept: the intercept is not shrunk.
static double *fit_ridge(double *const *rows, int count, int size, const double *ys, double penalty) {
  double *a = AV_NEW(double, size * size);
  double *b = AV_NEW(double, size);
  for (int j = 0; j < size; j++) {
    for (int k = 0; k < size; k++) {
      for (int i = 0; i < count; i++) a[j * size + k] += rows[i][j] * rows[i][k];
    }
    for (int i = 0; i < count; i++) b[j] += rows[i][j] * ys[i];
    if (j > 0) a[j * size + j] += penalty;
  }
  return solve(a, b, size);
}

// Move value towards zero by amount, stopping at zero.
static double soft_threshold(double value, double amount) {
  if (value > amount) return value - amount;
  if (value < -amount) return value + amount;
  return 0.0;
}

// Minimise ½·Σ(y - w·row)² + penalty·Σ|w_j| (j ≥ 1) by coordinate descent.
// Each coordinate in turn is set to its best value with the others held fixed; for the
// penalised ones that is the least-squares value pulled towards zero, and exactly zero if it
// is small. Sweeps stop when no coefficient moves by more than 1e-12.
static double *fit_lasso(double *const *rows, int count, int size, const double *ys, double penalty, int sweeps) {
  double *w = AV_NEW(double, size);
  double *residuals = AV_NEW(double, count);  // what the current coefficients leave unexplained
  memcpy(residuals, ys, sizeof(double) * (size_t)count);
  for (int sweep = 0; sweep < sweeps; sweep++) {
    double largest = 0.0;
    for (int j = 0; j < size; j++) {
      // rho: how well column j explains what the other coefficients leave over.
      double rho = 0.0;
      double norm = 0.0;
      for (int i = 0; i < count; i++) {
        rho += rows[i][j] * (residuals[i] + rows[i][j] * w[j]);
        norm += rows[i][j] * rows[i][j];
      }
      if (norm == 0.0) continue;
      const double updated = j == 0 ? rho / norm : soft_threshold(rho, penalty) / norm;
      const double change = updated - w[j];
      for (int i = 0; i < count; i++) residuals[i] -= rows[i][j] * change;
      if (largest < fabs(change)) largest = fabs(change);
      w[j] = updated;
    }
    if (largest < 1e-12) break;
  }
  return w;
}

// The polynomial at x, by Horner's rule.
static double evaluate(const double *w, int size, double x) {
  double value = 0.0;
  for (int j = size - 1; j >= 0; j--) value = value * x + w[j];
  return value;
}

static const double *curve(const AvPlane *plane, const double *w, int size) {
  double *line = AV_NEW(double, 2 * SAMPLES);
  for (int s = 0; s < SAMPLES; s++) {
    const double x = av_plane_x_min(plane) + (av_plane_x_max(plane) - av_plane_x_min(plane)) * s / (SAMPLES - 1);
    line[2 * s] = x;
    line[2 * s + 1] = evaluate(w, size, x);
  }
  return line;
}

// Fit once for each penalty 10^e, from the smallest. Return the coefficients of every fit.
static double **regularised_fits(AvPlane *plane, AvGrid *table, AvPlot *chart, AvTracer *t, const double *xs,
                                 const double *ys, int count, int degree, const char *kind, const int *exponents,
                                 int fit_count, int sweeps) {
  const int size = degree + 1;
  double **rows = AV_NEW(double *, count + 1);
  for (int i = 0; i < count; i++) rows[i] = features(xs[i], degree);
  double **fits = AV_NEW(double *, fit_count + 1);
  for (int f = 0; f < fit_count; f++) {
    const double penalty = power_of_ten(exponents[f]);
    av_set(t, "lambda", av_real(penalty));
    double *w = strcmp(kind, "ridge") == 0 ? fit_ridge(rows, count, size, ys, penalty)
                                           : fit_lasso(rows, count, size, ys, penalty, sweeps);
    fits[f] = w;
    for (int j = 0; j <= degree; j++) av_grid_set_real(table, f, j, w[j]);
    for (int j = 1; j <= degree; j++) av_plot_add(chart, av_format("w%d", j), exponents[f], w[j]);
    av_plane_path(plane, "fit", curve(plane, w, size), SAMPLES, false, "path");
    double error = 0.0;
    for (int i = 0; i < count; i++) {
      const double miss = ys[i] - evaluate(w, size, xs[i]);
      error += miss * miss;
    }
    av_set(t, "training error", av_real(error / (double)count));
  }
  return fits;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "path", "Fit");
  AvPlane *plane = av_plane(t, "data", av_get(input, "plane"));
  const AvJson *items = av_get(input, "points");
  const int count = av_len(items);
  double *xs = AV_NEW(double, count);
  double *ys = AV_NEW(double, count);
  for (int i = 0; i < count; i++) {
    const AvJson *item = av_at(items, i);
    av_plane_add(plane, av_at_real(item, 0), av_at_real(item, 1));
    xs[i] = av_at_real(item, 0);
    ys[i] = av_at_real(item, 1);
  }
  const int degree = (int)av_get_int(input, "degree");
  const AvJson *given = av_get(input, "exponents");
  const int fit_count = av_len(given);
  int *exponents = AV_NEW(int, fit_count + 1);
  for (int f = 0; f < fit_count; f++) exponents[f] = (int)av_at_int(given, f);
  const char **row_labels = AV_NEW(const char *, fit_count + 1);
  for (int f = 0; f < fit_count; f++) row_labels[f] = av_format("10^%d", exponents[f]);
  const char **col_labels = AV_NEW(const char *, degree + 1);
  for (int j = 0; j <= degree; j++) col_labels[j] = av_format("w%d", j);
  AvGrid *table = av_table(t, "coefficients", row_labels, fit_count, col_labels, degree + 1);
  const char **series = AV_NEW(const char *, degree + 1);
  for (int j = 1; j <= degree; j++) series[j - 1] = av_format("w%d", j);
  AvPlot *chart = av_plot(t, "shrinkage", series, degree, "log10 lambda", "coefficient");
  const char *kind = av_get_str(input, "kind");
  av_set(t, "penalty", av_str(kind));
  regularised_fits(plane, table, chart, t, xs, ys, count, degree, kind, exponents, fit_count,
                   (int)av_get_int(input, "sweeps"));
}

ALGOVIZ_TOPIC("machine-learning/ridge-regression", run);
