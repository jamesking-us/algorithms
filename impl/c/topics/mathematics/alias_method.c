// The alias method (Vose's version): rearrange n probabilities into n columns of equal height, each holding
// at most two outcomes, so that a sample takes one uniform column and one biased coin, whatever n is.
//
// Shares are kept exactly as integers: a weight w out of a total W becomes w * n, and a full column is W.
#include <math.h>
#include <stdint.h>
#include <string.h>

#include "algoviz/topic.h"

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

// The rectangle of column i from height lo to height hi, as four corners x0, y0, ... x3, y3.
static double *bar(int i, double lo, double hi) {
  double *box = AV_NEW(double, 8);
  const double corners[8] = {i + 0.1, lo, i + 0.9, lo, i + 0.9, hi, i + 0.1, hi};
  memcpy(box, corners, sizeof corners);
  return box;
}

static int index_of(const char *const *labels, int n, const char *label) {
  int i = 0;
  while (i < n && strcmp(labels[i], label) != 0) i++;
  return i;
}

typedef struct {
  int *own;          // each column's own share, out of the total weight
  int *alias;        // the outcome that fills the rest of the column, or -1
  int *own_point;    // the plane point for the column's own part
  int *alias_point;  // the plane point for its alias part, or -1
  int n;
} Table;

// Vose's construction.
static Table build(AvPlane *plane, const char *const *labels, const int *weights, int n, AvTracer *t) {
  int total = 0;
  for (int i = 0; i < n; i++) total += weights[i];
  int *scaled = AV_NEW(int, n);  // the share of each outcome, times n: a full column is `total`
  for (int i = 0; i < n; i++) scaled[i] = weights[i] * n;
  Table table = {AV_NEW(int, n), AV_NEW(int, n), AV_NEW(int, n), AV_NEW(int, n), n};
  for (int i = 0; i < n; i++) {
    table.alias[i] = -1;
    table.own_point[i] = -1;
    table.alias_point[i] = -1;
  }
  AvSymbolStack *small = av_symbol_stack(t, "small");
  AvSymbolStack *large = av_symbol_stack(t, "large");
  for (int i = 0; i < n; i++) {
    av_plane_filled_path(plane, labels[i], bar(i, 0.0, (double)scaled[i] / total), 4,
                         scaled[i] < total ? "frontier" : "visited");
  }
  for (int i = 0; i < n; i++) {
    if (scaled[i] < total) {
      av_symbol_stack_push(small, labels[i]);
    } else {
      av_symbol_stack_push(large, labels[i]);
    }
  }
  av_note(t,
          "Each outcome's probability times n is drawn as a bar: a full column is 1. Bars below 1 go on the small "
          "list, the rest on the large list");
  while (!av_symbol_stack_empty(small) && !av_symbol_stack_empty(large)) {
    const int lo = index_of(labels, n, av_symbol_stack_pop(small));
    const int hi = index_of(labels, n, av_symbol_stack_pop(large));
    table.own[lo] = scaled[lo];
    table.alias[lo] = hi;
    const double top = (double)scaled[lo] / total;
    av_plane_filled_path(plane, labels[lo], bar(lo, 0.0, top), 4, "done");
    av_plane_filled_path(plane, av_format("%s in column %s", labels[hi], labels[lo]), bar(lo, top, 1.0), 4, "path");
    table.own_point[lo] = av_plane_add_labelled(plane, lo + 0.5, top / 2, labels[lo], "dot");
    table.alias_point[lo] = av_plane_add_labelled(plane, lo + 0.5, (top + 1.0) / 2, labels[hi], "diamond");
    scaled[hi] = scaled[hi] + scaled[lo] - total;  // what the large one gave away to fill the column
    av_plane_filled_path(plane, labels[hi], bar(hi, 0.0, (double)scaled[hi] / total), 4,
                         scaled[hi] < total ? "frontier" : "visited");
    if (scaled[hi] < total) {
      av_symbol_stack_push(small, labels[hi]);
    } else {
      av_symbol_stack_push(large, labels[hi]);
    }
  }
  // Whatever is left is exactly full: the shares always add up to n columns.
  AvSymbolStack *stacks[] = {large, small};
  for (int s = 0; s < 2; s++) {
    AvSymbolStack *stack = stacks[s];
    while (!av_symbol_stack_empty(stack)) {
      const int i = index_of(labels, n, av_symbol_stack_pop(stack));
      table.own[i] = total;
      av_plane_filled_path(plane, labels[i], bar(i, 0.0, 1.0), 4, "done");
      table.own_point[i] = av_plane_add_labelled(plane, i + 0.5, 0.5, labels[i], "dot");
    }
  }
  return table;
}

// One draw: a column uniformly at random, then a coin that keeps the column's own outcome with probability
// own / total. Returns the outcome, and puts the column in *column.
static int sample(const Table *table, int total, AvPrng *prng, int *column) {
  *column = av_prng_next_int(prng, table->n);
  const int coin = av_prng_next_int(prng, total);
  return coin < table->own[*column] ? *column : table->alias[*column];
}

// The plain way to draw: a point along the weights laid end to end, found by walking the running sum.
// Returns the number of comparisons.
static int linear_search(const int *weights, int n, AvPrng *prng) {
  int total = 0;
  for (int i = 0; i < n; i++) total += weights[i];
  const int point = av_prng_next_int(prng, total);
  int running = 0;
  for (int i = 0; i < n; i++) {
    running += weights[i];
    if (point < running) return i + 1;
  }
  return n;
}

// Build the table, draw `samples` outcomes from it and return how often each came up.
static int *alias_method(const char *const *labels, const int *weights, int n, int samples, int shown, AvPrng *prng,
                         AvTracer *t) {
  int total = 0;
  int heaviest = weights[0];
  for (int i = 0; i < n; i++) {
    total += weights[i];
    if (weights[i] > heaviest) heaviest = weights[i];
  }
  const double tallest = (double)(heaviest * n) / total;
  AvJson *spec = av_json_object();
  av_json_put(spec, "x_min", av_int(0));
  av_json_put(spec, "x_max", av_int(n));
  av_json_put(spec, "y_min", av_int(0));
  av_json_put(spec, "y_max", av_real(1.15 * (tallest > 1.0 ? tallest : 1.0)));
  av_json_put(spec, "x_label", av_str("column"));
  av_json_put(spec, "y_label", av_str("probability times n"));
  AvPlane *plane = av_plane(t, "columns", spec);
  av_plane_path(plane, "full", ((double[]){0.0, 1.0, (double)n, 1.0}), 2, false, NULL);
  const Table table = build(plane, labels, weights, n, t);
  av_notef(t,
           "Every column is full and holds at most two outcomes. To sample: pick a column (1 in %d), then keep its own "
           "outcome with probability equal to its own height, else take its alias",
           n);
  int *counts = AV_NEW(int, n);
  AvArray *histogram = av_labelled_array(t, "samples", counts, n, labels);
  for (int k = 0; k < samples; k++) {
    if (k == shown) {
      av_notef(t, "Skipping ahead: %d more samples, each one column and one coin", samples - shown);
      av_pause(t);
    }
    int column;
    const int outcome = sample(&table, total, prng, &column);
    counts[outcome]++;
    if (k < shown) {
      av_plane_probe(plane, outcome == column ? table.own_point[column] : table.alias_point[column]);
      av_array_set(histogram, outcome, counts[outcome]);
    }
  }
  av_resume(t);
  for (int i = 0; i < n; i++) av_array_set(histogram, i, counts[i]);
  AvGrid *check = av_table(t, "check", ((const char *[]){"target", "drawn"}), 2, labels, n);
  for (int i = 0; i < n; i++) {
    av_grid_set(check, 0, i, samples * weights[i] / total);
    av_grid_set(check, 1, i, counts[i]);
  }
  int comparisons = 0;
  for (int k = 0; k < samples; k++) comparisons += linear_search(weights, n, prng);
  av_set(t, "linear search comparisons", av_int(comparisons));
  av_notef(t,
           "The target row is samples x probability, rounded down. Drawing the same number by walking the running sum "
           "took %s comparisons per sample on average; the alias table takes one column and one coin, however many "
           "outcomes there are",
           decimal((double)comparisons / samples));
  return counts;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "frontier", "Below 1: small");
  av_legend(t, "visited", "1 or more: large");
  av_legend(t, "done", "Own share");
  av_legend(t, "path", "Alias share");
  const char **labels = av_as_strs(av_get(input, "labels"));
  AvPrng prng = av_prng((uint64_t)av_get_int(input, "seed"));
  alias_method(labels, av_as_ints(av_get(input, "weights")), av_len(av_get(input, "weights")),
               (int)av_get_int(input, "samples"), (int)av_get_int(input, "shown"), &prng, t);
}

ALGOVIZ_TOPIC("mathematics/alias-method", run);
