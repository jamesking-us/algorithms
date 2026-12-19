// Online softmax: the softmax of a row of attention scores, and the attention output it weights, computed
// in one pass over the scores, a tile at a time. A running maximum keeps every exponent at or below zero; a
// running sum and a running output are kept relative to that maximum and rescaled by exp(old - new) whenever
// it grows. The whole row of scores is never needed at once, which is what lets tiled attention kernels keep
// only one tile in fast memory. The result is checked against the ordinary two-pass computation.
#include <math.h>

#include "algoviz/topic.h"

enum { MAX = 0, RESCALE = 1, SUM = 2, OUT1 = 3, OUT2 = 4 };  // the columns of the running table
static const char *const COLUMNS[] = {"max m", "rescale", "sum l", "out 1", "out 2"};
static const double LARGEST_EXPONENT = 709.0;  // exp of anything larger is beyond the largest double, about 1.8e308

// The number to two decimal places without trailing zeros, written the same way in every language.
static const char *decimal(double value) {
  const long long hundredths = (long long)(fabs(value) * 100.0 + 0.5);
  const char *text = av_format("%lld", hundredths / 100);
  if (hundredths % 100 != 0) {
    text = av_format("%s.%lld", text, hundredths % 100 / 10);
    if (hundredths % 10 != 0) text = av_format("%s%lld", text, hundredths % 10);
  }
  return value < 0.0 && hundredths > 0 ? av_format("-%s", text) : text;
}

// How big a rescale factor is, for a note.
static const char *size_of(double factor) {
  if (factor >= 0.01) return av_format(" = %s", decimal(factor));
  if (factor == 0.0) return ", which is 0 in a double: the earlier terms vanish";
  return ", less than 0.01";
}

typedef struct {
  double m;       // the final maximum
  double sum;     // the sum of exp(score - m)
  double out[2];  // the sum of exp(score - m) times each value row
} Pass;

// One pass over the scores, `tile` at a time. The attention output is out / sum.
static Pass online_pass(AvArray *scores, AvGrid *values, int tile, AvGrid *running, AvTracer *t) {
  const int n = av_array_size(scores);
  Pass p = {0.0, 0.0, {0.0, 0.0}};
  int rescales = 0;
  for (int start = 0; start < n; start += tile) {
    const int end = (start + tile < n ? start + tile : n) - 1;
    av_array_range(scores, "tile", start, end);
    const int row = av_grid_add_row(running, end > start ? av_format("%d-%d", start + 1, end + 1)
                                                         : av_format("%d", start + 1));
    AvInts seen = {0};  // the tile is read once
    for (int i = start; i <= end; i++) {
      const int score = av_array_get(scores, i);
      av_push(&seen, score);
    }
    int tile_max = seen.items[0];
    for (int k = 0; k < seen.len; k++) {
      if (tile_max < seen.items[k]) tile_max = seen.items[k];
    }
    if (start == 0) {
      p.m = tile_max;
      av_grid_set_text(running, row, RESCALE, "-");
    } else if (tile_max > p.m) {
      // The old terms were relative to m; they must be relative to tile_max.
      const double factor = av_exp(p.m - tile_max);
      av_notef(t, "The maximum grows from %s to %d: everything summed so far is multiplied by exp(%s - %d)%s",
               decimal(p.m), tile_max, decimal(p.m), tile_max, size_of(factor));
      p.m = tile_max;
      p.sum *= factor;
      p.out[0] *= factor;
      p.out[1] *= factor;
      rescales++;
      av_grid_set_real(running, row, RESCALE, factor);
      av_grid_mark(running, row, RESCALE, "active");
    } else {
      av_grid_set_text(running, row, RESCALE, "-");
    }
    for (int k = 0; k < seen.len; k++) {
      const double weight = av_exp(seen.items[k] - p.m);  // never more than 1
      const int v1 = av_grid_get(values, start + k, 0);
      const int v2 = av_grid_get(values, start + k, 1);
      p.sum += weight;
      p.out[0] += weight * v1;
      p.out[1] += weight * v2;
    }
    av_grid_set_real(running, row, MAX, p.m);
    av_grid_set_real(running, row, SUM, p.sum);
    av_grid_set_real(running, row, OUT1, p.out[0]);
    av_grid_set_real(running, row, OUT2, p.out[1]);
  }
  av_array_range(scores, "tile", 1, 0);
  av_set(t, "rescales", av_int(rescales));
  return p;
}

// The ordinary computation, for checking: find the maximum, then sum exp(score - maximum) and the
// weighted values, then divide.
static void two_pass(const int *scores, int n, const AvJson *values, double out[2]) {
  int m = scores[0];
  for (int i = 0; i < n; i++) {
    if (m < scores[i]) m = scores[i];
  }
  double total = 0.0;
  double out0 = 0.0;
  double out1 = 0.0;
  for (int i = 0; i < n; i++) {
    const double weight = av_exp(scores[i] - m);
    total += weight;
    out0 += weight * (int)av_at_int(av_at(values, i), 0);
    out1 += weight * (int)av_at_int(av_at(values, i), 1);
  }
  out[0] = out0 / total;
  out[1] = out1 / total;
}

// The softmax itself, from the final m and l: this needs a second read of every score.
static double *probabilities(AvArray *scores, AvGrid *values, double m, double total, int column) {
  double *result = AV_NEW(double, av_array_size(scores));
  for (int i = 0; i < av_array_size(scores); i++) {
    const int score = av_array_get(scores, i);
    const double p = av_exp(score - m) / total;
    av_grid_set_real(values, i, column, p);
    result[i] = p;
  }
  return result;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "active", "Rescaled");
  const int *raw_scores = av_as_ints(av_get(input, "scores"));
  const AvJson *raw_values = av_get(input, "values");
  const int tile = (int)av_get_int(input, "tile");
  const int n = av_len(av_get(input, "scores"));
  const char **labels = AV_NEW(const char *, n);
  for (int i = 0; i < n; i++) labels[i] = av_format("k%d", i + 1);
  AvArray *scores = av_labelled_array(t, "scores", raw_scores, n, labels);
  static const char *const value_columns[] = {"v1", "v2", "weight"};
  AvGrid *values = av_table(t, "values", labels, n, value_columns, 3);
  for (int i = 0; i < n; i++) {
    av_grid_set(values, i, 0, (int)av_at_int(av_at(raw_values, i), 0));
    av_grid_set(values, i, 1, (int)av_at_int(av_at(raw_values, i), 1));
  }
  static const char *const no_rows[1] = {NULL};
  AvGrid *running = av_table(t, "running", no_rows, 0, COLUMNS, 5);
  av_set(t, "tile size", av_int(tile));
  int largest = raw_scores[0];
  for (int i = 0; i < n; i++) {
    if (largest < raw_scores[i]) largest = raw_scores[i];
  }
  if (largest > LARGEST_EXPONENT) {
    const int digits = (int)(largest / av_log(10.0));
    av_notef(t,
             "A naive softmax would start with exp(%d), about 10^%d: beyond the largest double (about 1.8 x 10^308). It "
             "overflows to infinity and infinity / infinity is not a number. Subtracting the maximum first keeps every "
             "exponent at or below 0",
             largest, digits);
  }
  const Pass p = online_pass(scores, values, tile, running, t);
  const double result[2] = {p.out[0] / p.sum, p.out[1] / p.sum};
  const int row = av_grid_add_row(running, "o / l");
  av_grid_set_real(running, row, OUT1, result[0]);
  av_grid_set_real(running, row, OUT2, result[1]);
  av_grid_mark(running, row, OUT1, "done");
  av_grid_mark(running, row, OUT2, "done");
  double expected[2];
  two_pass(raw_scores, n, raw_values, expected);
  const double gap0 = fabs(result[0] - expected[0]);
  const double gap1 = fabs(result[1] - expected[1]);
  const double gap = gap0 < gap1 ? gap1 : gap0;
  const char *agreement = gap < 1e-12 ? "equal to 12 decimal places" : "different";
  av_notef(t,
           "Attention output (%s, %s) after one pass; the two-pass computation gives (%s, %s): %s. The weights "
           "themselves need a second read of the scores",
           decimal(result[0]), decimal(result[1]), decimal(expected[0]), decimal(expected[1]), agreement);
  probabilities(scores, values, p.m, p.sum, 2);
}

ALGOVIZ_TOPIC("language-models/online-softmax", run);
