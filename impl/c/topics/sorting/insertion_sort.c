// Insertion sort: grow a sorted prefix by sinking each new value into place.
#include "algoviz/topic.h"

static void insertion_sort(AvArray *a) {
  int n = av_array_size(a);
  for (int i = 1; i < n; i++) {
    av_array_range(a, "prefix", 0, i);  // a[0..i-1] is sorted; a[i] joins it
    for (int j = i; j > 0 && av_array_less(a, j, j - 1); j--) {
      av_array_swap(a, j - 1, j);
    }
  }
  av_array_range(a, "prefix", 0, -1);
  for (int i = 0; i < n; i++) {
    av_array_mark(a, i, "done");
  }
}

static void run(const AvJson *input, AvTracer *t) {
  AvArray *a = av_array_json(t, "a", av_get(input, "values"));
  insertion_sort(a);
}

ALGOVIZ_TOPIC("sorting/insertion-sort", run);
