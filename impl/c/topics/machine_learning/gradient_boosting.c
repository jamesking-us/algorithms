// Gradient boosting: fit a one-split tree to what the model still gets wrong, add a fraction of it, and repeat.
#include "algoviz/topic.h"

// A regression tree with one split: `left` for x below the threshold, `right` from it on.
typedef struct {
  double threshold;
  double left;
  double right;
} Stump;

static double stump_predict(const Stump *stump, double x) { return x < stump->threshold ? stump->left : stump->right; }

static int compare_reals(const void *a, const void *b) {
  const double x = *(const double *)a;
  const double y = *(const double *)b;
  return x < y ? -1 : y < x ? 1 : 0;
}

// The values sorted, each once. Returns how many are left at the front of `values`.
static int sorted_distinct(double *values, int n) {
  av_sort(values, n, sizeof(double), compare_reals);
  int distinct = 0;
  for (int k = 0; k < n; k++) {
    if (distinct == 0 || !(values[distinct - 1] == values[k])) values[distinct++] = values[k];
  }
  return distinct;
}

// The stump with the smallest squared error on the targets. False if every x is the same.
//
// Each side predicts the mean of its targets. A threshold is tried halfway between each two
// neighbouring x values; of equally good ones the first wins.
static bool fit_stump(const double *xs, const double *targets, int n, Stump *best) {
  double *values = AV_NEW(double, n);
  memcpy(values, xs, sizeof(double) * (size_t)n);
  const int distinct = sorted_distinct(values, n);
  bool found = false;
  double best_error = 0.0;
  for (int k = 0; k + 1 < distinct; k++) {
    const double threshold = (values[k] + values[k + 1]) / 2.0;
    double left_sum = 0.0;
    int left_count = 0;
    double right_sum = 0.0;
    int right_count = 0;
    for (int i = 0; i < n; i++) {
      if (xs[i] < threshold) {
        left_sum += targets[i];
        left_count++;
      } else {
        right_sum += targets[i];
        right_count++;
      }
    }
    const Stump stump = {threshold, left_sum / left_count, right_sum / right_count};
    double error = 0.0;
    for (int i = 0; i < n; i++) {
      const double miss = targets[i] - stump_predict(&stump, xs[i]);
      error += miss * miss;
    }
    if (!found || error < best_error) {
      found = true;
      *best = stump;
      best_error = error;
    }
  }
  return found;
}

typedef AV_VEC(Stump) Stumps;

// What the boosted model predicts at x: the starting constant plus a fraction of every stump, in order.
static double model_value(double base, double rate, const Stumps *stumps, double x) {
  double value = base;
  for (int k = 0; k < stumps->len; k++) value += rate * stump_predict(&stumps->items[k], x);
  return value;
}

// The model as a staircase across the plane: flat between thresholds, a step at each one.
// Returns the positions as x0, y0, x1, y1, ... and sets *n to how many there are.
static const double *model_line(const AvPlane *plane, double base, double rate, const Stumps *stumps, int *n) {
  double *thresholds = AV_NEW(double, stumps->len + 1);
  for (int k = 0; k < stumps->len; k++) thresholds[k] = stumps->items[k].threshold;
  const int distinct = sorted_distinct(thresholds, stumps->len);
  AvReals line = {0};
  double start = av_plane_x_min(plane);
  for (int k = 0; k < distinct; k++) {
    const double threshold = thresholds[k];
    const double value = model_value(base, rate, stumps, start);
    av_push(&line, start);
    av_push(&line, value);
    av_push(&line, threshold);
    av_push(&line, value);
    start = threshold;
  }
  const double value = model_value(base, rate, stumps, start);
  av_push(&line, start);
  av_push(&line, value);
  av_push(&line, av_plane_x_max(plane));
  av_push(&line, value);
  *n = line.len / 2;
  return line.items;
}

static const double *stump_line(const AvPlane *plane, const Stump *stump) {
  double *xy = AV_NEW(double, 8);
  const double corners[8] = {av_plane_x_min(plane), stump->left,  stump->threshold,      stump->left,
                             stump->threshold,      stump->right, av_plane_x_max(plane), stump->right};
  memcpy(xy, corners, sizeof corners);
  return xy;
}

static double mean_squared_error(const double *residuals, int n) {
  double total = 0.0;
  for (int i = 0; i < n; i++) total += residuals[i] * residuals[i];
  return total / (double)n;
}

static void show_model(AvPlane *data, double base, double rate, const Stumps *stumps) {
  int n = 0;
  const double *line = model_line(data, base, rate, stumps, &n);
  av_plane_path(data, "model", line, n, false, "path");
}

// Boost stumps for squared error. Fills the stumps, in the order they were added, and returns the starting constant.
static double gradient_boosting(AvPlane *data, AvPlane *errors, AvPlot *chart, AvTracer *t, const double *xs,
                                const double *ys, int n, double rate, int rounds, Stumps *stumps) {
  // Start from the best constant: the mean.
  double base = 0.0;
  for (int i = 0; i < n; i++) base += ys[i];
  base /= (double)n;
  show_model(data, base, rate, stumps);

  // For squared error the negative gradient is the residual: what is still left to explain.
  double *predictions = AV_NEW(double, n);
  for (int i = 0; i < n; i++) predictions[i] = base;
  double *residuals = AV_NEW(double, n);
  int *points = AV_NEW(int, n);
  for (int i = 0; i < n; i++) {
    residuals[i] = ys[i] - base;
    points[i] = av_plane_add(errors, xs[i], residuals[i]);
  }
  av_plot_add(chart, "error", 0, mean_squared_error(residuals, n));

  for (int round = 1; round <= rounds; round++) {
    av_set(t, "round", av_int(round));
    Stump stump;
    if (!fit_stump(xs, residuals, n, &stump)) {
      av_note(t, "Every point has the same x, so no stump can split them: the mean is already the best model");
      break;
    }
    av_plane_path(errors, "stump", stump_line(errors, &stump), 4, false, "active");
    av_set(t, "threshold", av_real(stump.threshold));
    av_push(stumps, stump);
    // Add a fraction of the stump to the model; every residual shrinks by that much of the stump.
    for (int i = 0; i < n; i++) {
      predictions[i] += rate * stump_predict(&stump, xs[i]);
      residuals[i] = ys[i] - predictions[i];
      av_plane_move(errors, points[i], xs[i], residuals[i]);
    }
    show_model(data, base, rate, stumps);
    av_plot_add(chart, "error", round, mean_squared_error(residuals, n));
  }
  return base;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "path", "Model");
  av_legend(t, "active", "Stump");
  AvPlane *data = av_plane(t, "data", av_get(input, "plane"));
  const AvJson *items = av_get(input, "points");
  const int n = av_len(items);
  double *xs = AV_NEW(double, n);
  double *ys = AV_NEW(double, n);
  for (int i = 0; i < n; i++) {
    const AvJson *point = av_at(items, i);
    av_plane_add(data, av_at_real(point, 0), av_at_real(point, 1));
    xs[i] = av_at_real(point, 0);
    ys[i] = av_at_real(point, 1);
  }
  AvPlane *errors = av_plane(t, "residuals", av_get(input, "residual_plane"));
  static const char *const series[] = {"error"};
  AvPlot *chart = av_plot(t, "error", series, 1, "round", "mean squared error");
  const double rate = av_get_real(input, "learning_rate");
  av_set(t, "learning rate", av_real(rate));
  Stumps stumps = {0};
  gradient_boosting(data, errors, chart, t, xs, ys, n, rate, (int)av_get_int(input, "rounds"), &stumps);
}

ALGOVIZ_TOPIC("machine-learning/gradient-boosting", run);
