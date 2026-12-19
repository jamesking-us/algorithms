// Calibration: does a classifier that says "90% sure" turn out right 90% of the time?
//
// The predictions are sorted into bins by confidence, and each bin's mean confidence is compared with the
// share of its predictions that were right: the reliability diagram. The expected calibration error (ECE)
// is the average gap. Temperature scaling then divides every score by one number T, chosen to minimise the
// negative log-likelihood, and the diagram is drawn again. The predictions are made up by a stated rule.
#include "algoviz/topic.h"

static const double GOLDEN = 0.6180339887498949;  // (sqrt(5) - 1) / 2

typedef struct {
  int count;
  double *scores;
  bool *right;
} Predictions;

// The stand-in classifier. Each prediction has a true margin m: it is right with probability sigmoid(m).
// What the classifier reports is a distorted score: m times a factor ("scale"), or m * m / pivot ("twist"),
// which is too small below the pivot and too large above it.
static Predictions make_predictions(AvPrng *prng, int count, double max_margin, const AvJson *rule) {
  Predictions made = {count, AV_NEW(double, count), AV_NEW(bool, count)};
  const bool scale = strcmp(av_get_str(rule, "kind"), "scale") == 0;
  for (int k = 0; k < count; k++) {
    const double margin = max_margin * av_prng_next_double(prng);
    const double chance = av_prng_next_double(prng);
    made.right[k] = chance < av_sigmoid(margin);
    if (scale) {
      made.scores[k] = margin * av_get_real(rule, "factor");
    } else {
      made.scores[k] = margin * margin / av_get_real(rule, "pivot");
    }
  }
  return made;
}

// log(sigmoid(x)), arranged so that neither tail overflows.
static double log_sigmoid(double x) {
  if (x >= 0.0) return -av_log(1.0 + av_exp(-x));
  return x - av_log(1.0 + av_exp(x));
}

// The mean of -log(probability given to what actually happened), with every score divided by T.
static double negative_log_likelihood(const Predictions *made, double temperature) {
  double total = 0.0;
  for (int k = 0; k < made->count; k++) {
    const double scaled = made->scores[k] / temperature;
    total -= made->right[k] ? log_sigmoid(scaled) : log_sigmoid(-scaled);
  }
  return total / (double)made->count;
}

// Predictions grouped by confidence, in equal slices of the range from 0.5 to 1.
typedef struct {
  int bins;
  int *count;
  double *confidence;  // the sum of the confidences in the bin
  int *right;
  int total;
} Bins;

static Bins make_bins(const Predictions *made, double temperature, int bins) {
  Bins result = {bins, AV_NEW(int, bins), AV_NEW(double, bins), AV_NEW(int, bins), made->count};
  for (int k = 0; k < made->count; k++) {
    const double c = av_sigmoid(made->scores[k] / temperature);
    const int slice = (int)((c - 0.5) * 2.0 * bins);
    const int b = bins - 1 < slice ? bins - 1 : slice;
    result.count[b]++;
    result.confidence[b] += c;
    if (made->right[k]) result.right[b]++;
  }
  return result;
}

static double mean_confidence(const Bins *bins, int b) { return bins->confidence[b] / bins->count[b]; }

static double accuracy_of(const Bins *bins, int b) { return (double)bins->right[b] / bins->count[b]; }

// The gap between confidence and accuracy in each bin, weighted by the share of predictions in it.
static double expected_calibration_error(const Bins *bins) {
  double sum = 0.0;
  for (int b = 0; b < bins->bins; b++) {
    if (bins->count[b] > 0) {
      const double gap = accuracy_of(bins, b) - mean_confidence(bins, b);
      sum += bins->count[b] * (gap >= 0.0 ? gap : -gap);
    }
  }
  return sum / bins->total;
}

// A share between 0 and 1 as a whole percentage.
static int percent(double x) { return (int)(x * 100.0 + 0.5); }

// Fill the table and draw one point per bin on the reliability diagram, joined by a line.
static AvInts show(const Bins *bins, AvGrid *table, AvPlane *diagram, const char *name, const char *state) {
  AvInts points = {0};
  AvReals line = {0};
  for (int b = 0; b < bins->bins; b++) {
    const int row = b;
    av_grid_set(table, row, 0, bins->count[b]);
    if (bins->count[b] == 0) {
      for (int column = 1; column < 4; column++) av_grid_set_text(table, row, column, "-");
      continue;
    }
    const double confidence = mean_confidence(bins, b);
    const double accuracy = accuracy_of(bins, b);
    av_grid_set(table, row, 1, percent(confidence));
    av_grid_set(table, row, 2, percent(accuracy));
    av_grid_set(table, row, 3, percent(accuracy) - percent(confidence));
    av_push(&points, av_plane_add_labelled(diagram, confidence, accuracy, NULL, "diamond"));
    av_push(&line, confidence);
    av_push(&line, accuracy);
  }
  av_plane_path(diagram, name, line.items, line.len / 2, false, state);
  return points;
}

// Scan a grid of temperatures for the lowest loss, then close in on the minimum by golden-section search.
// The loss is convex in 1 / T, so it has a single valley in T and narrowing a bracket around it is safe.
static double fit_temperature(const Predictions *made, double low, double high, int steps, AvPlot *chart) {
  const double width = (high - low) / (steps - 1);
  double best = low;
  double best_loss = 0.0;
  for (int k = 0; k < steps; k++) {
    const double temperature = low + width * k;
    const double loss = negative_log_likelihood(made, temperature);
    av_plot_add(chart, "loss", temperature, loss);
    if (k == 0 || loss < best_loss) {
      best = temperature;
      best_loss = loss;
    }
  }
  double a = low < best - width ? best - width : low;
  double b = best + width < high ? best + width : high;
  double left = b - GOLDEN * (b - a);
  double right_side = a + GOLDEN * (b - a);
  double left_loss = negative_log_likelihood(made, left);
  double right_loss = negative_log_likelihood(made, right_side);
  while (b - a > 1e-4) {
    if (left_loss < right_loss) {
      b = right_side;
      right_side = left;
      right_loss = left_loss;
      left = b - GOLDEN * (b - a);
      left_loss = negative_log_likelihood(made, left);
    } else {
      a = left;
      left = right_side;
      left_loss = right_loss;
      right_side = a + GOLDEN * (b - a);
      right_loss = negative_log_likelihood(made, right_side);
    }
  }
  return (a + b) / 2.0;
}

static void run(const AvJson *input, AvTracer *t) {
  AvPrng prng = av_prng((uint64_t)av_get_int(input, "seed"));
  const Predictions made =
      make_predictions(&prng, (int)av_get_int(input, "count"), av_get_real(input, "max_margin"), av_get(input, "rule"));
  const int count = (int)av_get_int(input, "bins");
  const char **labels = AV_NEW(const char *, count);
  for (int b = 0; b < count; b++) labels[b] = av_format("%d-%d%%", 50 + 50 * b / count, 50 + 50 * (b + 1) / count);
  av_legend(t, "target", "Before scaling");
  av_legend(t, "done", "After scaling");

  AvPlane *diagram = av_plane(t, "reliability", av_get(input, "plane"));
  av_plane_path(diagram, "perfect calibration", ((double[]){0.5, 0.5, 1.0, 1.0}), 2, false, NULL);
  AvGrid *table = av_table(t, "bins", labels, count, ((const char *[]){"count", "confidence %", "accuracy %", "gap"}), 4);
  const Bins before = make_bins(&made, 1.0, count);
  const AvInts points = show(&before, table, diagram, "before", "target");
  const double error_before = expected_calibration_error(&before);
  av_set(t, "ECE before", av_real(error_before));
  av_set(t, "loss before", av_real(negative_log_likelihood(&made, 1.0)));

  AvPlot *chart = av_plot(t, "loss", ((const char *[]){"loss"}), 1, "temperature", "negative log-likelihood");
  const AvJson *search = av_get(input, "search");
  const double temperature = fit_temperature(&made, av_get_real(search, "low"), av_get_real(search, "high"),
                                             (int)av_get_int(search, "steps"), chart);
  av_set(t, "temperature", av_real(temperature));
  av_set(t, "loss after", av_real(negative_log_likelihood(&made, temperature)));
  if (temperature > 0.95 && temperature < 1.05) {
    av_note(t, "The best temperature is almost exactly 1: dividing by it changes almost nothing");
  } else if (temperature > 1.0) {
    av_note(t, "The best temperature is above 1: dividing by it pulls every confidence towards 50%");
  } else {
    av_note(t, "The best temperature is below 1: dividing by it pushes every confidence away from 50%");
  }

  av_plane_remove_all(diagram, points.items, points.len);
  const Bins after = make_bins(&made, temperature, count);
  show(&after, table, diagram, "after", "done");
  const double error_after = expected_calibration_error(&after);
  av_set(t, "ECE after", av_real(error_after));
  if (error_before < 0.03) {
    av_note(t, "The classifier was already calibrated: every bin was within a few points of the diagonal, and still is");
  } else if (error_after < error_before / 2.0) {
    av_note(t, "One number was enough: the bins now lie along the diagonal, and no prediction changed its answer");
  } else {
    av_note(t, "One temperature cannot fix this: it moves every confidence the same way, and the errors here point both ways");
  }
}

ALGOVIZ_TOPIC("machine-learning/calibration", run);
