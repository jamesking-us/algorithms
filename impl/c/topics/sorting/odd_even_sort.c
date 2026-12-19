// Odd-even transposition sort: phases that compare disjoint neighbouring pairs, alternately starting at 0 and at 1.
#include "algoviz/topic.h"

static void odd_even_sort(AvArray *a, AvTracer *t) {
  int n = av_array_size(a);
  int quiet = 0;  // phases in a row without a swap: after two, every neighbouring pair is in order
  for (int phase = 0; phase < n; phase++) {  // n phases always suffice
    int first = phase % 2;                   // pairs (0,1), (2,3), ... then (1,2), (3,4), ...
    av_set(t, "phase", av_int(phase + 1));
    av_set(t, "pairs", av_str(first == 0 ? "(0,1), (2,3), ..." : "(1,2), (3,4), ..."));
    bool swapped = false;
    // The pairs of one phase share no position, so they could all be compared at the same time.
    for (int i = first; i < n - 1; i += 2) {
      if (av_array_less(a, i + 1, i)) {
        av_array_swap(a, i, i + 1);
        swapped = true;
      }
    }
    quiet = swapped ? 0 : quiet + 1;
    if (quiet == 2) {
      break;
    }
  }
  for (int i = 0; i < n; i++) {
    av_array_mark(a, i, "done");
  }
}

static void run(const AvJson *input, AvTracer *t) {
  AvArray *a = av_array_json(t, "a", av_get(input, "values"));
  odd_even_sort(a, t);
}

ALGOVIZ_TOPIC("sorting/odd-even-sort", run);
