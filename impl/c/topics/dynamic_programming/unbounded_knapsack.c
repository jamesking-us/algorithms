// Unbounded knapsack: the most valuable load that fits, when every item can be taken as often as you like.
#include "algoviz/topic.h"

// Return the items, by index and with repeats, of a most valuable load whose total weight fits in capacity.
static AvInts unbounded_knapsack(AvArray *weights, AvArray *values, int capacity, AvTracer *t) {
  const int n = av_array_size(weights);
  AvArray *best = av_array(t, "best", AV_NEW(int, capacity + 1), capacity + 1);
  // best[c]: the most value that fits in capacity c

  for (int c = 1; c <= capacity; c++) {
    av_array_pointer(best, "capacity", c);
    int top = 0;  // leave the knapsack empty
    for (int k = 0; k < n; k++) {
      int weight = av_array_get(weights, k);
      if (weight <= c) {
        int rest = av_array_get(best, c - weight);  // fill what is left after one copy of item k
        int value = av_array_get(values, k);
        if (rest + value > top) {
          top = rest + value;
        }
      }
    }
    av_array_set(best, c, top);
  }
  av_array_pointer(best, "capacity", -1);
  av_set(t, "best value", av_int(av_array_peek(best, capacity)));

  // Walk back: at each capacity find an item whose copy, added to the best for what remains, gives the best.
  AvInts taken = {0};
  int c = capacity;
  while (c > 0) {
    int found = -1;
    for (int k = 0; k < n; k++) {
      int weight = av_array_peek(weights, k);
      if (weight <= c && av_array_peek(best, c - weight) + av_array_peek(values, k) == av_array_peek(best, c)) {
        found = k;
        break;
      }
    }
    if (found == -1) {
      break;  // nothing fits in what is left
    }
    av_array_mark(best, c, "path");
    av_array_mark(weights, found, "path");
    av_array_mark(values, found, "path");
    av_push(&taken, found);
    c -= av_array_peek(weights, found);
  }
  if (c > 0) {
    av_set(t, "left empty", av_int(c));
  }
  const char *items = "";
  for (int k = 0; k < taken.len; k++) {
    items = av_format("%s%s%d", items, k == 0 ? "" : ", ", taken.items[k]);
  }
  av_set(t, "items", av_str(items));
  return taken;
}

static void run(const AvJson *input, AvTracer *t) {
  AvArray *weights = av_array_json(t, "weights", av_get(input, "weights"));
  AvArray *values = av_array_json(t, "values", av_get(input, "values"));
  unbounded_knapsack(weights, values, (int)av_get_int(input, "capacity"), t);
}

ALGOVIZ_TOPIC("dynamic-programming/unbounded-knapsack", run);
