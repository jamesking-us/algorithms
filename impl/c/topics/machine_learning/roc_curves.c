// ROC curves, AUC and precision-recall: how good is a classifier's score at putting positives above negatives?
//
// Every example has a score and a true class. A threshold turns scores into answers: at or above it, "positive".
// Lowering the threshold from the top score to the bottom one lets the examples in one at a time, and each step
// moves the true positive rate (the share of positives let in) or the false positive rate (the share of negatives
// let in). The ROC curve plots one against the other; the area under it (AUC) is computed by the trapezoid rule and
// checked against its other meaning: the share of positive-negative pairs that the scores put in the right order.
#include "algoviz/topic.h"

// Scores from 0 to 100, scattered around a mean, rounded to a multiple of `step`. A stand-in classifier.
static void make_scores(AvPrng *prng, int *scores, int count, double mean, double spread, int step) {
  for (int n = 0; n < count; n++) {
    double value = mean + spread * av_prng_next_gaussian(prng);
    value = value < 0.0 ? 0.0 : (value > 100.0 ? 100.0 : value);
    const int whole = (int)(value + 0.5);
    scores[n] = (whole + step / 2) / step * step;
  }
}

typedef struct {
  int index;
  int score;
  bool positive;
} Example;

static int by_rank(const void *a, const void *b) {
  const Example *x = a;
  const Example *y = b;
  if (x->score != y->score) return x->score > y->score ? -1 : 1;
  if (x->positive != y->positive) return x->positive ? -1 : 1;
  return x->index < y->index ? -1 : (x->index > y->index ? 1 : 0);
}

// The examples from the highest score to the lowest; on a tie positives first, then by number.
static int *ranked(const int *scores, const bool *positive, int count) {
  Example *examples = AV_NEW(Example, count);
  for (int k = 0; k < count; k++) examples[k] = (Example){k, scores[k], positive[k]};
  av_sort(examples, count, sizeof(Example), by_rank);
  int *order = AV_NEW(int, count);
  for (int k = 0; k < count; k++) order[k] = examples[k].index;
  return order;
}

// The other meaning of AUC: the share of (positive, negative) pairs where the positive scores higher, a tie
// counting one half. Every pair is compared.
static double pair_auc(const int *scores, const bool *positive, int count) {
  long halves = 0;
  long pairs = 0;
  for (int p = 0; p < count; p++) {
    if (!positive[p]) continue;
    for (int n = 0; n < count; n++) {
      if (positive[n]) continue;
      pairs++;
      if (scores[p] > scores[n]) {
        halves += 2;
      } else if (scores[p] == scores[n]) {
        halves += 1;
      }
    }
  }
  return (double)halves / (2.0 * (double)pairs);
}

static void run(const AvJson *input, AvTracer *t) {
  AvPrng prng = av_prng((uint64_t)av_get_int(input, "seed"));
  const int step = (int)av_get_int(input, "step");
  const int total_positive = (int)av_get_int(input, "positives");
  const int total_negative = (int)av_get_int(input, "negatives");
  const int count = total_positive + total_negative;
  int *scores = AV_NEW(int, count);
  make_scores(&prng, scores, total_positive, av_get_real(input, "positive_mean"), av_get_real(input, "spread"), step);
  make_scores(&prng, scores + total_positive, total_negative, av_get_real(input, "negative_mean"),
              av_get_real(input, "spread"), step);
  bool *positive = AV_NEW(bool, count);
  for (int k = 0; k < count; k++) positive[k] = k < total_positive;
  av_legend(t, "done", "True positive (let in)");
  av_legend(t, "rejected", "False positive (let in)");

  const int *order = ranked(scores, positive, count);
  int *values = AV_NEW(int, count);
  const char **labels = AV_NEW(const char *, count);
  for (int k = 0; k < count; k++) {
    values[k] = scores[order[k]];
    labels[k] = positive[order[k]] ? "+" : "-";
  }
  AvArray *bars = av_labelled_array(t, "scores", values, count, labels);
  AvPlane *roc = av_plane(t, "ROC curve", av_get(input, "plane"));
  av_plane_path(roc, "chance", ((const double[]){0.0, 0.0, 1.0, 1.0}), 2, false, "visited");
  av_plane_path(roc, "ROC", ((const double[]){0.0, 0.0}), 1, false, "path");
  // The curve as x0, y0, x1, y1, ..., with room for the corner (1, 0) that closes the area under it.
  double *curve = AV_NEW(double, 2 * (count + 2));
  int points = 1;
  static const char *const precision_series[] = {"precision"};
  AvPlot *chart = av_plot_with(t, "precision-recall", precision_series, 1, "recall", "precision",
                               ((AvPlotOptions){.y_min = 0, .y_max = 1}));
  av_plot_reference(chart, "share of positives", (double)total_positive / (double)(total_positive + total_negative));

  int true_positives = 0;
  int false_positives = 0;
  double area = 0.0;
  int i = 0;
  while (i < count) {
    const int threshold = scores[order[i]];
    av_set(t, "threshold", av_int(threshold));
    // Everything scoring at least the threshold is let in together: tied examples move as one.
    while (i < count && scores[order[i]] == threshold) {
      if (positive[order[i]]) {
        true_positives++;
        av_array_mark(bars, i, "done");
      } else {
        false_positives++;
        av_array_mark(bars, i, "rejected");
      }
      i++;
    }
    av_array_pointer(bars, "threshold", i - 1);
    av_set(t, "true positives", av_int(true_positives));
    av_set(t, "false positives", av_int(false_positives));
    const double x = (double)false_positives / total_negative;
    const double y = (double)true_positives / total_positive;
    area += (x - curve[2 * (points - 1)]) * (y + curve[2 * (points - 1) + 1]) / 2.0;
    curve[2 * points] = x;
    curve[2 * points + 1] = y;
    points++;
    av_plane_extend(roc, "ROC", x, y);
    av_plot_add(chart, "precision", (double)true_positives / total_positive,
                (double)true_positives / (true_positives + false_positives));
  }

  curve[2 * points] = 1.0;
  curve[2 * points + 1] = 0.0;
  av_plane_filled_path(roc, "area", curve, points + 1, "path");
  av_set(t, "AUC by trapezoids", av_real(area));
  av_set(t, "AUC by pairs", av_real(pair_auc(scores, positive, count)));
  av_notef(t,
           "The area under the curve is the share of positive-negative pairs the scores put in order, a tie counting "
           "half: %d pairs, the same number both ways",
           total_positive * total_negative);
  if (total_negative >= 4 * total_positive) {
    av_notef(t,
             "With %d negatives to %d positives a small false positive rate is still many false positives: the ROC "
             "curve looks good while precision falls towards the share of positives",
             total_negative, total_positive);
  } else if (area < 0.6) {
    av_note(t, "The curve hugs the diagonal: the scores barely separate the classes, and the area is near one half");
  }
}

ALGOVIZ_TOPIC("machine-learning/roc-curves", run);
