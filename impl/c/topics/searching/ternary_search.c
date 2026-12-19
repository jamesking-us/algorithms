// Ternary search: find the peak of values that rise and then fall.
#include "algoviz/topic.h"

// Return the index of the maximum of a unimodal array.
// The values must strictly increase up to the maximum and strictly decrease after it
// (either side may be empty). Requires a.size() >= 1.
static int ternary_search(AvArray *a) {
  int lo = 0;
  int hi = av_array_size(a) - 1;
  av_array_range(a, "search", lo, hi);
  while (lo < hi) {
    int third = (hi - lo) / 3;
    int m1 = lo + third;
    int m2 = hi - third;
    av_array_pointer(a, "m1", m1);
    av_array_pointer(a, "m2", m2);
    if (av_array_less(a, m1, m2)) {
      lo = m1 + 1;  // still rising at m1: the peak is to its right
    } else {
      hi = m2 - 1;  // already falling at m2: the peak is to its left
    }
    av_array_range(a, "search", lo, hi);
  }
  av_array_pointer(a, "m1", -1);
  av_array_pointer(a, "m2", -1);
  av_array_mark(a, lo, "path");
  return lo;
}

static void run(const AvJson *input, AvTracer *t) {
  AvArray *a = av_array_json(t, "a", av_get(input, "values"));
  ternary_search(a);
}

ALGOVIZ_TOPIC("searching/ternary-search", run);
