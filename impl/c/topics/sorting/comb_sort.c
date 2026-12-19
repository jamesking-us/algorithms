// Comb sort: bubble sort over values a gap apart, the gap shrinking by a factor of 1.3 until it is 1.
#include "algoviz/topic.h"

static void comb_sort(AvArray *a, AvTracer *t) {
  int n = av_array_size(a);
  int gap = n;
  bool done = false;
  while (!done) {
    gap = gap * 10 / 13;  // divide by 1.3, in integers so that every language agrees
    if (gap <= 1) {
      gap = 1;
      done = true;  // with gap 1 this is bubble sort: a pass without a swap ends it
    }
    av_set(t, "gap", av_int(gap));
    for (int i = 0; i < n - gap; i++) {
      if (av_array_less(a, i + gap, i)) {
        av_array_swap(a, i, i + gap);
        done = false;
      }
    }
  }
  for (int i = 0; i < n; i++) {
    av_array_mark(a, i, "done");
  }
}

static void run(const AvJson *input, AvTracer *t) {
  AvArray *a = av_array_json(t, "a", av_get(input, "values"));
  comb_sort(a, t);
}

ALGOVIZ_TOPIC("sorting/comb-sort", run);
