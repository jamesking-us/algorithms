// Split conformal prediction: turning a classifier's scores into sets of classes with a coverage promise.
//
// A calibration set the classifier has not seen gives one number per example: how far the classifier was from
// being sure of the true class. A high quantile of those numbers becomes a threshold, and for a new example
// every class that is not further off than the threshold goes into the prediction set. If the new examples
// are like the calibration ones, the true class is in the set at least as often as was asked for.
//
// The classifier itself is a stand-in: its scores are generated, stronger for the true class, plus noise.
#include "algoviz/topic.h"

static const double EVERYTHING = 2.0;  // a threshold no score can exceed: every class is included

static void softmax(const double *logits, int n, double *exps) {
  for (int k = 0; k < n; k++) exps[k] = av_exp(logits[k]);
  double total = 0.0;
  for (int k = 0; k < n; k++) total += exps[k];
  for (int k = 0; k < n; k++) exps[k] /= total;
}

// One example: its true class, and the probabilities the stand-in classifier gives to each class.
typedef struct {
  int label;
  double *probabilities;
} Example;

static Example new_example(AvPrng *prng, int classes, double strength, double *logits) {
  Example example = {av_prng_next_int(prng, classes), AV_NEW(double, classes)};
  for (int k = 0; k < classes; k++) {
    const double noise = av_prng_next_gaussian(prng);
    logits[k] = (k == example.label ? strength : 0.0) + noise;
  }
  softmax(logits, classes, example.probabilities);
  return example;
}

// The non-conformity score of class k: 1 minus its probability. Small means "fits well".
static double score(const Example *example, int k) { return 1.0 - example->probabilities[k]; }

// A sorted copy, smallest first, by insertion sort.
static double *in_order(const double *scores, int n) {
  double *ordered = AV_NEW(double, n > 0 ? n : 1);
  for (int k = 0; k < n; k++) ordered[k] = scores[k];
  for (int a = 1; a < n; a++) {
    int b = a;
    while (b > 0 && ordered[b] < ordered[b - 1]) {
      const double swap = ordered[b];
      ordered[b] = ordered[b - 1];
      ordered[b - 1] = swap;
      b--;
    }
  }
  return ordered;
}

// Which of the sorted calibration scores to use: the ⌈(count + 1)·target/100⌉-th smallest.
//
// The "+ 1" stands for the new example itself; without it the sets come out slightly too small.
static int rank_needed(int count, int target) { return ((count + 1) * target + 99) / 100; }

static double threshold_from(const double *ordered, int n, int rank) { return rank <= n ? ordered[rank - 1] : EVERYTHING; }

static int hundredths(double x) { return (int)(x * 100.0 + 0.5); }

static void run(const AvJson *input, AvTracer *t) {
  const int classes = av_len(av_get(input, "classes"));
  const char **names = av_as_strs(av_get(input, "classes"));
  const int target = (int)av_get_int(input, "target");
  const int count = (int)av_get_int(input, "calibration");
  const int tests = (int)av_get_int(input, "test");
  const int runs = (int)av_get_int(input, "runs");
  const int shown = (int)av_get_int(input, "shown");
  const int every = (int)av_get_int(input, "every");
  const double strength = av_get_real(input, "strength");
  const double test_strength = av_get_real(input, "test_strength");
  const bool shifted = test_strength != strength;
  AvPrng prng = av_prng((uint64_t)av_get_int(input, "seed"));
  av_legend(t, "active", "In the prediction set");
  av_legend(t, "target", "True class left out");
  av_set(t, "coverage asked for %", av_int(target));
  av_set(t, "calibration points", av_int(count));

  static const char *const no_rows[1] = {NULL};
  double *logits = AV_NEW(double, classes);
  double *scores = AV_NEW(double, count > 0 ? count : 1);
  AvGrid *table = NULL;
  AvPlot *coverage = NULL;
  AvPlot *sizes = NULL;
  AvGrid *summary = NULL;
  int lowest = tests;  // the fewest and the most test sets that any one run covered
  int highest = 0;
  int covered_overall = 0;
  for (int attempt = 0; attempt < runs; attempt++) {
    // Calibrate: score every calibration example by its true class, and read off the threshold.
    for (int n = 0; n < count; n++) {
      const Example example = new_example(&prng, classes, strength, logits);
      scores[n] = score(&example, example.label);
    }
    const double *ordered = in_order(scores, count);
    const int rank = rank_needed(count, target);
    const double threshold = threshold_from(ordered, count, rank);
    if (attempt == 0) {
      AvPlot *ranks = av_plot(t, "calibration scores", ((const char *[]){"sorted scores", "threshold"}), 2, "rank",
                              "calibration score");
      for (int k = 0; k < count; k++) av_plot_add(ranks, "sorted scores", k + 1, ordered[k]);
      av_set(t, "rank needed", av_int(rank));
      if (rank <= count) {
        av_plot_add(ranks, "threshold", 1, threshold);
        av_plot_add(ranks, "threshold", count, threshold);
        av_set(t, "threshold", av_real(threshold));
        av_notef(t, "The calibration scores in order: the threshold is score number %d of %d, so %d of the %d fall at or below it",
                 rank, count, rank, count);
      } else {
        av_notef(t, "%d calibration points are too few for %d%%: the rank needed, %d, is past the end, so every class has to go into every set",
                 count, target, rank);
      }
      const char **columns = AV_NEW(const char *, classes + 1);
      for (int k = 0; k < classes; k++) columns[k] = names[k];
      columns[classes] = "set size";
      table = av_table(t, "test points", no_rows, 0, columns, classes + 1);
      coverage = av_plot(t, "coverage", ((const char *[]){"covered so far", "asked for"}), 2, "test points", "coverage %");
      sizes = av_plot(t, "set size", ((const char *[]){"average set size"}), 1, "test points", "classes per set");
      av_plot_add(coverage, "asked for", 0, target);
      av_plot_add(coverage, "asked for", tests, target);
    }

    // Predict: a class goes into the set when its score is within the threshold.
    int covered = 0;
    int size_total = 0;
    for (int j = 0; j < tests; j++) {
      const Example example = new_example(&prng, classes, test_strength, logits);
      int size = 0;
      bool holds_truth = false;
      int row = -1;
      if (attempt == 0 && j < shown) row = av_grid_add_row(table, av_format("%d %s", j + 1, names[example.label]));
      for (int k = 0; k < classes; k++) {
        const bool inside = score(&example, k) <= threshold;
        if (inside) {
          size++;
          if (k == example.label) holds_truth = true;
        }
        if (row >= 0) {
          av_grid_set(table, row, k, hundredths(example.probabilities[k]));
          if (inside) {
            av_grid_mark(table, row, k, "active");
          } else if (k == example.label) {
            av_grid_mark(table, row, k, "target");
          }
        }
      }
      if (row >= 0) av_grid_set(table, row, classes, size);
      if (holds_truth) covered++;
      size_total += size;
      if (attempt == 0 && ((j + 1) % every == 0 || j + 1 == tests)) {
        av_plot_add(coverage, "covered so far", j + 1, covered * 100.0 / (j + 1));
        av_plot_add(sizes, "average set size", j + 1, (double)size_total / (j + 1));
      }
    }

    if (covered < lowest) lowest = covered;
    if (covered > highest) highest = covered;
    covered_overall += covered;
    if (attempt == 0) {
      av_set(t, "coverage %", av_real(covered * 100.0 / tests));
      av_set(t, "average set size", av_real((double)size_total / tests));
    }
    if (runs > 1) {
      if (attempt == 0) {
        summary = av_table(t, "runs", no_rows, 0, ((const char *[]){"threshold", "coverage %", "average set size"}), 3);
        av_notef(t, "That was one calibration set. %d more runs follow, each with fresh calibration and test points",
                 runs - 1);
      }
      const int line = av_grid_add_row(summary, av_format("run %d", attempt + 1));
      if (rank <= count) {
        av_grid_set_real(summary, line, 0, threshold);
      } else {
        av_grid_set_text(summary, line, 0, "none");
      }
      av_grid_set_real(summary, line, 1, covered * 100.0 / tests);
      av_grid_set_real(summary, line, 2, (double)size_total / tests);
      if (covered * 100 < target * tests) av_grid_mark(summary, line, 1, "target");
    }
  }

  const int total = tests * runs;
  const bool met = covered_overall * 100 >= target * total;
  const char *held = av_format("%d of the %d test sets hold the true class", covered_overall, total);
  if (runs > 1) {
    av_set(t, "coverage over all runs %", av_real(covered_overall * 100.0 / total));
    av_notef(t, "Between %d and %d of each run's %d test sets hold the true class: with %d calibration points the threshold is partly luck",
             lowest, highest, tests, count);
  }
  if (met && runs > 1) {
    av_notef(t, "Over all the runs %s; %d%% was asked for. The promise is about this average, not about any one run", held,
             target);
  } else if (met) {
    av_notef(t, "%s; %d%% was asked for", held, target);
  } else if (shifted) {
    av_notef(t, "The test points are not like the calibration points, so the promise no longer applies: only %s, short of %d%%",
             held, target);
  } else {
    av_notef(t, "%s, below %d%%: the promise is an average over calibration sets, and a single test set can fall either side",
             held, target);
  }
}

ALGOVIZ_TOPIC("machine-learning/conformal-prediction", run);
