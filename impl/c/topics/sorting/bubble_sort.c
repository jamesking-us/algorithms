// Bubble sort, stopping early when a pass makes no swap.
#include "algoviz/topic.h"

static void bubble_sort(AvArray *a) {
  int end = av_array_size(a) - 1;  // everything after `end` is in its final position
  bool swapped = true;
  while (end > 0 && swapped) {
    swapped = false;
    for (int j = 0; j < end; ++j) {
      if (av_array_less(a, j + 1, j)) {
        av_array_swap(a, j, j + 1);
        swapped = true;
      }
    }
    av_array_mark(a, end, "done");
    --end;
  }
  for (int i = end; i >= 0; --i) {  // no swap in the last pass: the rest is in order too
    av_array_mark(a, i, "done");
  }
}

static void run(const AvJson *input, AvTracer *t) {
  AvArray *a = av_array_json(t, "a", av_get(input, "values"));
  bubble_sort(a);
}

ALGOVIZ_TOPIC("sorting/bubble-sort", run);
