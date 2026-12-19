// Cocktail shaker sort: bubble sort with passes in both directions, so small values travel as fast as large ones.
#include "algoviz/topic.h"

static void cocktail_shaker_sort(AvArray *a, AvTracer *t) {
  int start = 0;
  int end = av_array_size(a) - 1;  // everything outside start..end is in its final position
  int passes = 0;
  while (start < end) {
    av_array_range(a, "unsorted", start, end);
    bool swapped = false;
    for (int j = start; j < end; j++) {  // left to right: carry the largest value to the end
      if (av_array_less(a, j + 1, j)) {
        av_array_swap(a, j, j + 1);
        swapped = true;
      }
    }
    av_array_mark(a, end, "done");
    end--;
    passes++;
    av_set(t, "passes", av_int(passes));
    if (!swapped || start == end) {
      break;
    }

    av_array_range(a, "unsorted", start, end);
    swapped = false;
    for (int j = end; j > start; j--) {  // right to left: carry the smallest value to the start
      if (av_array_less(a, j, j - 1)) {
        av_array_swap(a, j - 1, j);
        swapped = true;
      }
    }
    av_array_mark(a, start, "done");
    start++;
    passes++;
    av_set(t, "passes", av_int(passes));
    if (!swapped) {
      break;
    }
  }
  av_array_range(a, "unsorted", 0, -1);
  for (int i = start; i <= end; i++) {  // no swap in the last pass: the rest is in order too
    av_array_mark(a, i, "done");
  }
}

static void run(const AvJson *input, AvTracer *t) {
  AvArray *a = av_array_json(t, "a", av_get(input, "values"));
  cocktail_shaker_sort(a, t);
}

ALGOVIZ_TOPIC("sorting/cocktail-shaker-sort", run);
