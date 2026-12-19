// Double descent: test error falls, peaks where the model can just fit the training points, then falls again.
//
// Noisy samples of a curve are fitted with the first p Legendre polynomials, for growing p. Each fit is the
// least-squares solution of smallest norm: with fewer features than points that is ordinary least squares,
// with more it is the interpolating fit with the smallest weights. It is found by solving the regularised
// normal equations with a ridge term so small that it only decides between the interpolating fits.
#include "algoviz/topic.h"

// The curve the data are noisy samples of.
static double target(double x) { return av_sin(3.0 * x); }

// The first `count` Legendre polynomials at x, by their three-term recurrence.
static double *legendre(double x, int count) {
  double *values = AV_NEW(double, count > 2 ? count : 2);
  values[0] = 1.0;
  values[1] = x;
  for (int k = 1; k < count - 1; k++) values[k + 1] = ((2 * k + 1) * x * values[k] - k * values[k - 1]) / (k + 1);
  return values;
}

// Solve a·x = b by Gaussian elimination with partial pivoting. `a` (n rows) and `b` are overwritten.
static double *solve(double **a, double *b, int n) {
  for (int column = 0; column < n; column++) {
    int pivot = column;
    for (int row = column + 1; row < n; row++) {
      if (fabs(a[row][column]) > fabs(a[pivot][column])) pivot = row;
    }
    double *swap_row = a[column];
    a[column] = a[pivot];
    a[pivot] = swap_row;
    const double swap_value = b[column];
    b[column] = b[pivot];
    b[pivot] = swap_value;
    for (int row = column + 1; row < n; row++) {
      const double factor = a[row][column] / a[column][column];
      for (int k = column; k < n; k++) a[row][k] -= factor * a[column][k];
      b[row] -= factor * b[column];
    }
  }
  double *x = AV_NEW(double, n);
  for (int row = n; row-- > 0;) {
    double total = b[row];
    for (int k = row + 1; k < n; k++) total -= a[row][k] * x[k];
    x[row] = total / a[row][row];
  }
  return x;
}

static double **new_matrix(int rows, int cols) {
  double **m = AV_NEW(double *, rows);
  for (int r = 0; r < rows; r++) m[r] = AV_NEW(double, cols);
  return m;
}

// The weights w minimising |features·w - ys|² + ridge·|w|².
//
// As the ridge goes to zero this is the least-squares fit of smallest norm. With no more features than
// points, solve the p by p system (FᵀF + ridge·I)·w = Fᵀy. With more, solve the n by n system
// (F·Fᵀ + ridge·I)·a = y and take w = Fᵀa: the same w, from a smaller and better-behaved system.
static double *fit(double **features, int p, const double *ys, int n, double ridge) {
  if (p <= n) {
    double **gram = new_matrix(p, p);
    double *right = AV_NEW(double, p);
    for (int i = 0; i < p; i++) {
      for (int j = 0; j < p; j++) {
        double total = 0.0;
        for (int k = 0; k < n; k++) total += features[k][i] * features[k][j];
        gram[i][j] = total;
      }
      gram[i][i] += ridge;
      double total = 0.0;
      for (int k = 0; k < n; k++) total += features[k][i] * ys[k];
      right[i] = total;
    }
    return solve(gram, right, p);
  }
  double **gram = new_matrix(n, n);
  for (int i = 0; i < n; i++) {
    for (int j = 0; j < n; j++) {
      double total = 0.0;
      for (int k = 0; k < p; k++) total += features[i][k] * features[j][k];
      gram[i][j] = total;
    }
    gram[i][i] += ridge;
  }
  double *right = AV_NEW(double, n);
  for (int i = 0; i < n; i++) right[i] = ys[i];
  const double *a = solve(gram, right, n);
  double *weights = AV_NEW(double, p);
  for (int k = 0; k < p; k++) {
    double total = 0.0;
    for (int i = 0; i < n; i++) total += features[i][k] * a[i];
    weights[k] = total;
  }
  return weights;
}

static double predict(const double *weights, int p, double x) {
  const double *basis = legendre(x, p);
  double total = 0.0;
  for (int k = 0; k < p; k++) total += weights[k] * basis[k];
  return total;
}

static double mean_squared_error(const double *weights, int p, const double *xs, const double *ys, int count) {
  double total = 0.0;
  for (int k = 0; k < count; k++) {
    const double gap = predict(weights, p, xs[k]) - ys[k];
    total += gap * gap;
  }
  return total / (double)count;
}

// An error in thousandths, to the nearest whole one: small errors would otherwise print with an exponent.
static long long thousandths(double x) { return (long long)(x * 1000.0 + 0.5); }

static double clamp(double value, double low, double high) { return value < low ? low : value > high ? high : value; }

static void run(const AvJson *input, AvTracer *t) {
  const int count = (int)av_get_int(input, "points");
  const double noise = av_get_real(input, "noise");
  const double ridge = av_get_real(input, "ridge");
  const int nsizes = av_len(av_get(input, "sizes"));
  const int *sizes = av_as_ints(av_get(input, "sizes"));
  AvPrng prng = av_prng((uint64_t)av_get_int(input, "seed"));
  // Training points evenly spaced, each a sample of the curve plus noise.
  double *xs = AV_NEW(double, count);
  double *ys = AV_NEW(double, count);
  for (int k = 0; k < count; k++) {
    const double x = count > 1 ? -0.95 + 1.9 * k / (count - 1) : 0.0;
    const double bump = av_prng_next_gaussian(&prng);
    xs[k] = x;
    ys[k] = target(x) + noise * bump;
  }
  // Test points: the curve itself, on a fine grid.
  const int grid = (int)av_get_int(input, "grid");
  double *test_xs = AV_NEW(double, grid);
  double *test_ys = AV_NEW(double, grid);
  for (int k = 0; k < grid; k++) {
    test_xs[k] = -1.0 + 2.0 * k / (grid - 1);
    test_ys[k] = target(test_xs[k]);
  }

  av_legend(t, "done", "The true curve");
  av_legend(t, "target", "The fitted curve");
  AvPlane *plane = av_plane(t, "data", av_get(input, "plane"));
  const double low = av_plane_y_min(plane);
  const double high = av_plane_y_max(plane);
  double *truth = AV_NEW(double, 2 * grid);
  for (int k = 0; k < grid; k++) {
    truth[2 * k] = test_xs[k];
    truth[2 * k + 1] = test_ys[k];
  }
  av_plane_path(plane, "truth", truth, grid, false, "done");
  for (int k = 0; k < count; k++) av_plane_add(plane, xs[k], clamp(ys[k], low, high));
  AvPlot *chart = av_plot(t, "error", ((const char *[]){"test", "train"}), 2, "features", "mean squared error");
  av_set(t, "training points", av_int(count));

  int worst = 0;
  double worst_error = 0.0;
  double last_error = 0.0;
  double *curve = AV_NEW(double, 2 * grid);
  for (int index = 0; index < nsizes; index++) {
    const int p = sizes[index];
    double **features = AV_NEW(double *, count);
    for (int k = 0; k < count; k++) features[k] = legendre(xs[k], p);
    const double *weights = fit(features, p, ys, count, ridge);
    const double train_error = mean_squared_error(weights, p, xs, ys, count);
    const double test_error = mean_squared_error(weights, p, test_xs, test_ys, grid);
    av_set(t, "features", av_int(p));
    // A fit that leaves the picture is drawn along its edge.
    for (int k = 0; k < grid; k++) {
      curve[2 * k] = test_xs[k];
      curve[2 * k + 1] = clamp(predict(weights, p, test_xs[k]), low, high);
    }
    av_plane_path(plane, "fit", curve, grid, false, "target");
    av_plot_add(chart, "train", p, train_error);
    av_plot_add(chart, "test", p, test_error);
    if (p == count) {
      const char *lead = av_format("%d features for %d points: ", p, count);
      if (ridge > 1e-6) {
        av_notef(t, "%sthe fit could reach every point, but the ridge makes the weights that takes too costly", lead);
      } else if (noise == 0.0) {
        av_notef(t, "%sone fit passes through them all, and with no noise in the points it lies on the curve", lead);
      } else {
        av_notef(t, "%sthe fit must pass through every noisy point, and only one fit can", lead);
      }
    }
    if (index == 0 || test_error > worst_error) {
      worst = p;
      worst_error = test_error;
    }
    last_error = test_error;
  }

  av_set(t, "worst test error at features", av_int(worst));
  av_set(t, "worst test error x 1000", av_int(thousandths(worst_error)));
  av_set(t, "last test error x 1000", av_int(thousandths(last_error)));
  if (worst_error > 10.0 * last_error && count - 2 <= worst && worst <= count + 2) {
    av_notef(t, "Test error peaks at %d features, where the model can only just fit the %d points, and falls again beyond",
             worst, count);
  } else {
    av_notef(t, "No peak stands out near %d features in this sweep", count);
  }
}

ALGOVIZ_TOPIC("machine-learning/double-descent", run);
