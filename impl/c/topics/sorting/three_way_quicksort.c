// Quicksort with three-way partitioning (first element as pivot).
#include "algoviz/topic.h"

static void sort(AvArray *a, AvTracer *t, int lo, int hi) {
  av_enter_with(t, "sort", {"lo", av_int(lo)}, {"hi", av_int(hi)});
  av_array_range(a, "subarray", lo, hi);
  if (lo < hi) {
    // The pivot is the value that starts at a[lo]. Throughout the loop:
    //   a[lo..lt-1] < pivot,  a[lt..i-1] == pivot,  a[i..gt] not examined yet,  a[gt+1..hi] > pivot.
    int lt = lo;
    int i = lo + 1;
    int gt = hi;
    av_array_range(a, "pivot block", lt, i - 1);
    while (i <= gt) {
      if (av_array_less(a, i, lt)) {  // smaller: swap it in front of the pivot block
        av_array_swap(a, lt, i);
        lt++;
        i++;
        av_array_range(a, "pivot block", lt, i - 1);
      } else if (av_array_less(a, lt, i)) {  // larger: swap it to the far end
        av_array_swap(a, i, gt);
        gt--;
      } else {  // equal: the pivot block grows
        i++;
        av_array_range(a, "pivot block", lt, i - 1);
      }
    }
    for (int k = lt; k <= gt; k++) {
      av_array_mark(a, k, "done");
    }
    av_array_range(a, "pivot block", 0, -1);
    sort(a, t, lo, lt - 1);
    sort(a, t, gt + 1, hi);
  } else if (lo == hi) {
    av_array_mark(a, lo, "done");
  }
  av_exit(t);
}

static void three_way_quicksort(AvArray *a, AvTracer *t) {
  sort(a, t, 0, av_array_size(a) - 1);
  av_array_range(a, "subarray", 0, -1);
}

static void run(const AvJson *input, AvTracer *t) {
  AvArray *a = av_array_json(t, "a", av_get(input, "values"));
  three_way_quicksort(a, t);
}

ALGOVIZ_TOPIC("sorting/three-way-quicksort", run);
