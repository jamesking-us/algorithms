// Quicksort with Lomuto partitioning (last element as pivot).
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

static void sort(AvArray *a, AvTracer *t, int lo, int hi) {
  av_enter_with(t, "sort", {"lo", av_int(lo)}, {"hi", av_int(hi)});
  av_array_range(a, "subarray", lo, hi);
  if (lo < hi) {
    int p = partition(a, lo, hi);
    sort(a, t, lo, p - 1);
    sort(a, t, p + 1, hi);
  } else if (lo == hi) {
    av_array_mark(a, lo, "done");
  }
  av_exit(t);
}

static void quicksort(AvArray *a, AvTracer *t) { sort(a, t, 0, av_array_size(a) - 1); }

static void run(const AvJson *input, AvTracer *t) {
  AvArray *a = av_array_json(t, "a", av_get(input, "values"));
  quicksort(a, t);
}

ALGOVIZ_TOPIC("sorting/quicksort", run);
