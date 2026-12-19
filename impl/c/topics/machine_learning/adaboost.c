// AdaBoost: train one-question classifiers in turn, each on the points the ones before it got wrong, and let them vote.
#include <math.h>

#include "algoviz/topic.h"

static const char *const AXES[] = {"x", "y"};

// Predicts `sign` (+1 or -1) where the coordinate on `axis` is below the threshold, and the opposite elsewhere.
typedef struct {
  int axis;
  double threshold;
  int sign;
} Stump;

static int stump_predict(const Stump *stump, double x, double y) {
  const double value = stump->axis == 0 ? x : y;
  return value < stump->threshold ? stump->sign : -stump->sign;
}

// The number to two decimal places without trailing zeros, written the same way in every language.
static const char *decimal(double value) {
  const long long hundredths = (long long)floor(fabs(value) * 100.0 + 0.5);
  const char *text = av_format("%lld", hundredths / 100);
  if (hundredths % 100 != 0) {
    text = av_format("%s.%lld", text, hundredths % 100 / 10);
    if (hundredths % 10 != 0) text = av_format("%s%lld", text, hundredths % 10);
  }
  return value < 0.0 && hundredths > 0 ? av_format("-%s", text) : text;
}

// The stump as a rule, such as "x < 3.5 is +".
static const char *describe(const Stump *stump) {
  return av_format("%s < %s is %s", AXES[stump->axis], decimal(stump->threshold), stump->sign > 0 ? "+" : "-");
}

static int compare_reals(const void *a, const void *b) {
  const double x = *(const double *)a;
  const double y = *(const double *)b;
  return x < y ? -1 : y < x ? 1 : 0;
}

// The stump with the smallest weighted error, and that error. False if every point is in the same place.
//
// Thresholds lie halfway between neighbouring values on each axis; each is tried both ways
// round. Of equally good stumps the first one tried wins.
static bool best_stump(const double *xs, const double *ys, const int *labels, const double *weights, int n,
                       Stump *best, double *best_error) {
  bool found = false;
  *best_error = 0.0;
  for (int axis = 0; axis < 2; axis++) {
    double *values = AV_NEW(double, n);
    memcpy(values, axis == 0 ? xs : ys, sizeof(double) * (size_t)n);
    av_sort(values, n, sizeof(double), compare_reals);
    int distinct = 0;
    for (int k = 0; k < n; k++) {
      if (distinct == 0 || !(values[distinct - 1] == values[k])) values[distinct++] = values[k];
    }
    for (int k = 0; k + 1 < distinct; k++) {
      const double threshold = (values[k] + values[k + 1]) / 2.0;
      static const int signs[] = {1, -1};
      for (int s = 0; s < 2; s++) {
        const Stump stump = {axis, threshold, signs[s]};
        double error = 0.0;
        for (int i = 0; i < n; i++) {
          if (stump_predict(&stump, xs[i], ys[i]) != labels[i]) error += weights[i];
        }
        if (!found || error < *best_error) {
          found = true;
          *best = stump;
          *best_error = error;
        }
      }
    }
  }
  return found;
}

typedef struct {
  AV_VEC(Stump) stumps;
  AvReals alphas;
} Ensemble;

// The weighted vote at a position: positive means class +, negative class -.
static double score(const Ensemble *ensemble, double x, double y) {
  double total = 0.0;
  for (int k = 0; k < ensemble->stumps.len; k++) {
    total += ensemble->alphas.items[k] * stump_predict(&ensemble->stumps.items[k], x, y);
  }
  return total;
}

static double score_field(void *context, double x, double y) { return score(context, x, y); }

static const double *boundary(const AvPlane *plane, const Stump *stump) {
  double *xy = AV_NEW(double, 4);
  if (stump->axis == 0) {
    xy[0] = stump->threshold, xy[1] = av_plane_y_min(plane), xy[2] = stump->threshold, xy[3] = av_plane_y_max(plane);
  } else {
    xy[0] = av_plane_x_min(plane), xy[1] = stump->threshold, xy[2] = av_plane_x_max(plane), xy[3] = stump->threshold;
  }
  return xy;
}

// Boost stumps for up to `rounds` rounds. Fills the ensemble with the stumps and their votes.
static void adaboost(AvPlane *plane, AvGrid *table, AvPlot *chart, AvTracer *t, const int *points, const int *labels,
                     int n, int rounds, Ensemble *ensemble) {
  double *xs = AV_NEW(double, n);
  double *ys = AV_NEW(double, n);
  for (int i = 0; i < n; i++) {
    xs[i] = av_plane_x(plane, points[i]);
    ys[i] = av_plane_y(plane, points[i]);
  }
  double *weights = AV_NEW(double, n);
  for (int i = 0; i < n; i++) weights[i] = 1.0 / n;
  for (int i = 0; i < n; i++) av_grid_set_real(table, 0, i, weights[i]);
  for (int round = 1; round <= rounds; round++) {
    av_set(t, "round", av_int(round));
    Stump stump;
    double error = 0.0;
    if (!best_stump(xs, ys, labels, weights, n, &stump, &error)) {
      av_note(t, "Every point is in the same place, so no stump can split them");
      break;
    }
    av_set(t, "weighted error", av_real(error));
    if (error >= 0.5) {
      av_note(t, "No stump does better than a coin toss on these weights, so boosting stops");
      break;
    }
    // The stump's say in the vote: large when its weighted error is small.
    double floor_error = error;
    if (floor_error < 1e-10) floor_error = 1e-10;
    const double alpha = 0.5 * av_log((1.0 - error) / floor_error);
    av_set(t, "alpha", av_real(alpha));
    av_push(&ensemble->stumps, stump);
    av_push(&ensemble->alphas, alpha);
    av_plane_path(plane, av_format("round %d: %s", round, describe(&stump)), boundary(plane, &stump), 2, false, NULL);

    // Reweight: mistakes are multiplied by e^alpha, hits by e^-alpha, then all are scaled to sum to one.
    AvInts wrong = {0};
    AvInts right = {0};
    double total = 0.0;
    for (int i = 0; i < n; i++) {
      const int vote = stump_predict(&stump, xs[i], ys[i]);
      if (vote != labels[i]) {
        av_push(&wrong, points[i]);
      } else {
        av_push(&right, points[i]);
      }
      weights[i] *= av_exp(-alpha * labels[i] * vote);
      total += weights[i];
    }
    for (int i = 0; i < n; i++) {
      weights[i] /= total;
      av_grid_set_real(table, 0, i, weights[i]);
    }
    av_plane_mark_all(plane, right.items, right.len, "idle");
    av_plane_mark_all(plane, wrong.items, wrong.len, "target");

    av_plane_field(plane, 21, 21, score_field, ensemble, false);
    int mistakes = 0;
    for (int i = 0; i < n; i++) {
      if ((score(ensemble, xs[i], ys[i]) > 0.0 ? 1 : -1) != labels[i]) mistakes++;
    }
    av_plot_add(chart, "weighted error", round, error);
    av_plot_add(chart, "vote's error", round, (double)mistakes / n);
    if (error == 0.0) {
      av_note(t, "This stump alone classifies every point correctly, so there is nothing left to boost");
      break;
    }
  }
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "target", "Misclassified");
  AvPlane *plane = av_plane(t, "data", av_get(input, "plane"));
  const AvJson *items = av_get(input, "points");
  const int n = av_len(items);
  int *points = AV_NEW(int, n);
  int *labels = AV_NEW(int, n);
  for (int i = 0; i < n; i++) {
    const AvJson *item = av_at(items, i);
    const int label = (int)av_at_int(item, 2);
    const int point =
        av_plane_add_labelled(plane, av_at_real(item, 0), av_at_real(item, 1), av_format("%d", i + 1), "dot");
    av_plane_group(plane, point, label);
    points[i] = point;
    labels[i] = label == 1 ? 1 : -1;
  }
  const char **names = AV_NEW(const char *, n + 1);
  for (int i = 0; i < n; i++) names[i] = av_format("%d", i + 1);
  static const char *const rows[] = {"weight"};
  AvGrid *table = av_table(t, "weights", rows, 1, names, n);
  static const char *const series[] = {"weighted error", "vote's error"};
  AvPlot *chart = av_plot(t, "error", series, 2, "round", "error");
  Ensemble ensemble = {{0}, {0}};
  adaboost(plane, table, chart, t, points, labels, n, (int)av_get_int(input, "rounds"), &ensemble);

  // The final classifier is the weighted vote; show which points it still gets wrong.
  AvInts wrong = {0};
  for (int i = 0; i < n; i++) {
    const double vote = score(&ensemble, av_plane_x(plane, points[i]), av_plane_y(plane, points[i]));
    if ((vote > 0.0 ? 1 : -1) != labels[i]) av_push(&wrong, points[i]);
  }
  av_plane_mark_all(plane, points, n, "idle");
  av_plane_mark_all(plane, wrong.items, wrong.len, "target");
  av_set(t, "vote's mistakes", av_int(wrong.len));
}

ALGOVIZ_TOPIC("machine-learning/adaboost", run);
