// Shellsort with Knuth's gap sequence (..., 40, 13, 4, 1).
#include "algoviz/topic.h"

static void shellsort(AvArray *a, AvTracer *t) {
  int n = av_array_size(a);
  int gap = 1;
  while (gap < n / 3) {
    gap = 3 * gap + 1;  // 1, 4, 13, 40, ...
  }
  while (gap >= 1) {
    av_set(t, "gap", av_int(gap));
    // Insertion sort, but comparing and swapping values `gap` positions apart.
    for (int i = gap; i < n; i++) {
      for (int j = i; j >= gap && av_array_less(a, j, j - gap); j -= gap) {
        av_array_swap(a, j - gap, j);
      }
    }
    gap /= 3;
  }
  for (int i = 0; i < n; i++) {
    av_array_mark(a, i, "done");
  }
}

static void run(const AvJson *input, AvTracer *t) {
  AvArray *a = av_array_json(t, "a", av_get(input, "values"));
  shellsort(a, t);
}

ALGOVIZ_TOPIC("sorting/shellsort", run);
