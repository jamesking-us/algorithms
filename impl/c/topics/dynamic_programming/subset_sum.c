// Subset sum: can some of the numbers be chosen so that they add up to the target?
#include "algoviz/topic.h"

// Write the indices of values that add up to target to *chosen, or return false if no subset does.
static bool subset_sum(const int *values, int n, int target, AvTracer *t, AvInts *chosen) {
  const char **row_labels = AV_NEW(const char *, n + 1);
  row_labels[0] = "none";
  for (int k = 0; k < n; k++) {
    row_labels[k + 1] = av_format("%d", values[k]);
  }
  const char **col_labels = AV_NEW(const char *, target + 1);
  for (int s = 0; s <= target; s++) {
    col_labels[s] = av_format("%d", s);
  }
  AvGrid *dp = av_table(t, "dp", row_labels, n + 1, col_labels, target + 1);
  av_grid_set(dp, 0, 0, 1);  // choosing nothing adds up to 0
  for (int s = 1; s <= target; s++) {
    av_grid_set(dp, 0, s, 0);
  }

  for (int i = 1; i <= n; i++) {
    const int value = values[i - 1];
    for (int s = 0; s <= target; s++) {
      int reachable = av_grid_get(dp, i - 1, s);  // without this number
      if (reachable == 0 && value <= s) {
        reachable = av_grid_get(dp, i - 1, s - value);  // with this number
      }
      av_grid_set(dp, i, s, reachable);
    }
  }

  if (av_grid_value(dp, n, target) == 0) {
    av_note(t, "No subset adds up to the target");
    return false;
  }

  // Walk back from the corner: a number is needed only where the cell above holds 0.
  int s = target;
  for (int i = n; i > 0; i--) {
    if (av_grid_value(dp, i - 1, s) == 1) {
      av_grid_mark(dp, i, s, "visited");
    } else {
      av_grid_mark(dp, i, s, "path");
      av_push(chosen, i - 1);
      s -= values[i - 1];
    }
  }
  for (int lo = 0, hi = chosen->len - 1; lo < hi; lo++, hi--) {
    int x = chosen->items[lo];
    chosen->items[lo] = chosen->items[hi];
    chosen->items[hi] = x;
  }
  return true;
}

static void run(const AvJson *input, AvTracer *t) {
  const AvJson *values = av_get(input, "values");
  AvInts chosen = {0};
  subset_sum(av_as_ints(values), av_len(values), (int)av_get_int(input, "target"), t, &chosen);
}

ALGOVIZ_TOPIC("dynamic-programming/subset-sum", run);
