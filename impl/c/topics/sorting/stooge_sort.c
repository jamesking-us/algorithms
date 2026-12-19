// Stooge sort: sort the first two thirds, then the last two thirds, then the first two thirds again.
#include "algoviz/topic.h"

// Sort a[lo..hi].
static void sort(AvArray *a, AvTracer *t, int lo, int hi) {
  av_enter_with(t, "sort", {"lo", av_int(lo)}, {"hi", av_int(hi)});
  av_array_range(a, "part", lo, hi);
  if (av_array_less(a, hi, lo)) {
    av_array_swap(a, lo, hi);
  }
  if (hi - lo + 1 > 2) {
    int third = (hi - lo + 1) / 3;
    sort(a, t, lo, hi - third);  // first two thirds
    sort(a, t, lo + third, hi);  // last two thirds: the largest third is now in place
    sort(a, t, lo, hi - third);  // first two thirds again
  }
  av_exit(t);
}

static void stooge_sort(AvArray *a, AvTracer *t) {
  if (av_array_size(a) > 0) {
    sort(a, t, 0, av_array_size(a) - 1);
  }
  av_array_range(a, "part", 0, -1);
  for (int i = 0; i < av_array_size(a); i++) {
    av_array_mark(a, i, "done");
  }
}

static void run(const AvJson *input, AvTracer *t) {
  AvArray *a = av_array_json(t, "a", av_get(input, "values"));
  stooge_sort(a, t);
}

ALGOVIZ_TOPIC("sorting/stooge-sort", run);
