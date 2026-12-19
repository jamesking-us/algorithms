// 0/1 knapsack: the most valuable set of items that fits, where each item is taken or left.
#include "algoviz/topic.h"

// Return the indices of a most valuable set of items whose total weight fits in capacity.
static AvInts knapsack(const int *weights, const int *values, int n, int capacity, AvTracer *t) {
  const char **row_labels = AV_NEW(const char *, n + 1);
  row_labels[0] = "none";
  for (int k = 0; k < n; k++) {
    row_labels[k + 1] = av_format("w%d v%d", weights[k], values[k]);
  }
  const char **col_labels = AV_NEW(const char *, capacity + 1);
  for (int c = 0; c <= capacity; c++) {
    col_labels[c] = av_format("%d", c);
  }
  AvGrid *dp = av_table(t, "dp", row_labels, n + 1, col_labels, capacity + 1);
  for (int c = 0; c <= capacity; c++) {
    av_grid_set(dp, 0, c, 0);  // with no items to choose from, the knapsack is worth nothing
  }

  for (int i = 1; i <= n; i++) {
    const int weight = weights[i - 1];
    const int value = values[i - 1];
    for (int c = 0; c <= capacity; c++) {
      int skip = av_grid_get(dp, i - 1, c);
      if (weight > c) {
        av_grid_set(dp, i, c, skip);  // the item does not fit
      } else {
        int rest = av_grid_get(dp, i - 1, c - weight);
        av_grid_set(dp, i, c, skip > rest + value ? skip : rest + value);
      }
    }
  }
  av_set(t, "best value", av_int(av_grid_value(dp, n, capacity)));

  // Walk back from the corner: a value that differs from the one above means the item was taken.
  AvInts taken = {0};
  int c = capacity;
  for (int i = n; i > 0; i--) {
    if (av_grid_value(dp, i, c) != av_grid_value(dp, i - 1, c)) {
      av_grid_mark(dp, i, c, "path");
      av_push(&taken, i - 1);
      c -= weights[i - 1];
    } else {
      av_grid_mark(dp, i, c, "visited");
    }
  }
  for (int lo = 0, hi = taken.len - 1; lo < hi; lo++, hi--) {
    int x = taken.items[lo];
    taken.items[lo] = taken.items[hi];
    taken.items[hi] = x;
  }
  return taken;
}

static void run(const AvJson *input, AvTracer *t) {
  const AvJson *weights = av_get(input, "weights");
  knapsack(av_as_ints(weights), av_as_ints(av_get(input, "values")), av_len(weights),
           (int)av_get_int(input, "capacity"), t);
}

ALGOVIZ_TOPIC("dynamic-programming/knapsack-01", run);
