// Selection sort: repeatedly move the smallest remaining value to the front.
#include "algoviz/topic.h"

static void selection_sort(AvArray *a) {
  int n = av_array_size(a);
  for (int i = 0; i < n - 1; i++) {
    int smallest = i;
    av_array_pointer(a, "smallest", smallest);
    for (int j = i + 1; j < n; j++) {
      if (av_array_less(a, j, smallest)) {
        smallest = j;
        av_array_pointer(a, "smallest", smallest);
      }
    }
    av_array_swap(a, i, smallest);
    av_array_mark(a, i, "done");
  }
  av_array_pointer(a, "smallest", -1);
  if (n > 0) {
    av_array_mark(a, n - 1, "done");  // the one value left is the largest
  }
}

static void run(const AvJson *input, AvTracer *t) {
  AvArray *a = av_array_json(t, "a", av_get(input, "values"));
  selection_sort(a);
}

ALGOVIZ_TOPIC("sorting/selection-sort", run);
