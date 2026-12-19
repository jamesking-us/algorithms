// Quickselect: the value that sorting would put at index k, without sorting everything.
#include "algoviz/topic.h"

// Move everything smaller than the pivot to its left; return the pivot's index.
static int partition(AvArray *a, int lo, int hi) {
  av_array_mark(a, hi, "pivot");
  int i = lo;
  for (int j = lo; j < hi; j++) {
    if (av_array_less(a, j, hi)) {
      av_array_swap(a, i, j);
      i++;
    }
  }
  av_array_swap(a, i, hi);
  av_array_mark(a, i, "done");
  return i;
}

// Return the k-th smallest value, counting from k = 0 for the minimum.
// Rearranges a so that the answer is at index k. Requires 0 <= k < a.size().
static int quickselect(AvArray *a, AvTracer *t, int k) {
  av_set(t, "k", av_int(k));
  av_array_pointer(a, "k", k);
  int lo = 0;
  int hi = av_array_size(a) - 1;
  while (lo < hi) {
    av_array_range(a, "search", lo, hi);
    int p = partition(a, lo, hi);
    if (p == k) {
      break;
    }
    if (k < p) {
      hi = p - 1;
    } else {
      lo = p + 1;
    }
  }
  av_array_range(a, "search", k, k);
  int answer = av_array_get(a, k);
  av_array_mark(a, k, "path");
  return answer;
}

static void run(const AvJson *input, AvTracer *t) {
  AvArray *a = av_array_json(t, "a", av_get(input, "values"));
  quickselect(a, t, (int)av_get_int(input, "k"));
}

ALGOVIZ_TOPIC("searching/quickselect", run);
