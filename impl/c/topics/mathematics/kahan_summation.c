// Kahan summation: carry the low-order part that each floating-point addition rounds away in a second variable,
// the compensation, and feed it back into the next addition. Compared with adding naively, adding the smallest
// first and adding in pairs, against the exact sum.
//
// The terms are whole numbers, so every sum the doubles produce is a whole number too, and the exact sum is
// computed with 64-bit integers. Doubles hold every whole number up to 2^53 exactly; above it they are 2 apart.
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "algoviz/topic.h"

// The sum of values[lo:hi], as the sum of its two halves.
static double pairwise(const double *values, int lo, int hi) {
  if (hi - lo == 1) return values[lo];
  const int mid = (lo + hi) / 2;
  const double left = pairwise(values, lo, mid);
  const double right = pairwise(values, mid, hi);
  return left + right;
}

// The terms in order of size, smallest first, ties in their original order (insertion sort).
static int64_t *smallest_first(const int64_t *terms, int n) {
  int64_t *order = AV_NEW(int64_t, n);
  memcpy(order, terms, sizeof(int64_t) * (size_t)n);
  for (int i = 1; i < n; i++) {
    for (int k = i; k > 0 && llabs(order[k - 1]) > llabs(order[k]); k--) {
      const int64_t swap = order[k - 1];
      order[k - 1] = order[k];
      order[k] = swap;
    }
  }
  return order;
}

// Add the terms four ways and put the error of each (naive, smallest first, pairwise and Kahan), and last
// the error of the double nearest to the exact sum, in errors.
static void summation(const int64_t *terms, int n, AvTracer *t, int64_t errors[5]) {
  static const char *const series[] = {"naive", "smallest first", "Kahan", "compensation"};
  AvPlot *chart = av_plot_with(t, "running error", series, 4, "terms added", "computed - exact",
                               ((AvPlotOptions){.steps = series, .step_count = 4}));
  AvGrid *table = av_table(t, "results", ((const char *[]){"naive", "smallest first", "pairwise", "Kahan", "nearest double"}),
                           5, ((const char *[]){"error"}), 1);
  const int64_t *ordered = smallest_first(terms, n);
  int64_t exact = 0;  // the true running sum, in 64-bit integers
  int64_t exact_sorted = 0;
  double naive = 0.0;
  double sorted_sum = 0.0;
  double total = 0.0;  // Kahan's running sum
  double c = 0.0;      // Kahan's compensation: minus the part of the sum that has been rounded away
  for (int i = 0; i < n; i++) {
    const double x = (double)terms[i];
    exact += terms[i];
    exact_sorted += ordered[i];
    naive = naive + x;
    sorted_sum = sorted_sum + (double)ordered[i];
    const double y = x - c;      // the term, corrected by what the last addition lost
    const double s = total + y;  // big + small: the low bits of y are lost here
    c = (s - total) - y;         // (what was really added) - (what we meant to add)
    total = s;
    av_plot_add(chart, "naive", i + 1, (double)((int64_t)naive - exact));
    av_plot_add(chart, "smallest first", i + 1, (double)((int64_t)sorted_sum - exact_sorted));
    av_plot_add(chart, "Kahan", i + 1, (double)((int64_t)total - exact));
    av_plot_add(chart, "compensation", i + 1, (double)(-(int64_t)c));
  }
  double *values = AV_NEW(double, n);
  for (int i = 0; i < n; i++) values[i] = (double)terms[i];
  const double in_pairs = pairwise(values, 0, n);
  const int64_t results[4] = {(int64_t)naive, (int64_t)sorted_sum, (int64_t)in_pairs, (int64_t)total};
  for (int row = 0; row < 4; row++) {
    const int64_t error = results[row] - exact;
    errors[row] = error;
    av_grid_set(table, row, 0, (int)error);
    av_grid_mark(table, row, 0, error == 0 ? "done" : "rejected");
  }
  // The exact sum rounded once: the best any sum of doubles can return.
  const int64_t nearest = (int64_t)(double)exact;
  av_grid_set(table, 4, 0, (int)(nearest - exact));
  av_set(t, "exact sum", av_str(av_format("%lld", (long long)exact)));
  errors[4] = nearest - exact;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "done", "Exact");
  av_legend(t, "rejected", "Off");
  const AvJson *list = av_get(input, "terms");
  const int n = av_len(list);
  int64_t *terms = AV_NEW(int64_t, n);
  for (int i = 0; i < n; i++) terms[i] = av_at_int(list, i);
  av_notef(t,
           "Add %d whole numbers in doubles. Up to 2^53 = 9007199254740992 doubles are 1 apart, above it "
           "2 apart, and so on: a sum that falls between two doubles is rounded to the nearer one",
           n);
  int64_t errors[5];
  summation(terms, n, t, errors);
  av_set(t, "naive error", av_int((int)errors[0]));
  av_set(t, "Kahan error", av_int((int)errors[3]));
  av_notef(t, "Off by: naive %lld, smallest first %lld, pairwise %lld, Kahan %lld", (long long)errors[0],
           (long long)errors[1], (long long)errors[2], (long long)errors[3]);
  if (errors[4] == 0) {
    av_note(t, "The exact sum is itself a double, so a perfect method would be off by 0");
  } else {
    av_notef(t, "The exact sum falls between two doubles: the nearer is off by %lld, and no method can do better",
             (long long)errors[4]);
  }
  if (errors[3] != errors[4]) {
    int64_t size = 0;
    for (int i = 0; i < n; i++) size += llabs(terms[i]);
    av_notef(t,
             "Kahan's promise is an error of about two roundings of the sum of the sizes of the terms, %lld here, not "
             "of the sum itself: when terms cancel, the compensation is rounded away too",
             (long long)size);
  }
}

ALGOVIZ_TOPIC("mathematics/kahan-summation", run);
