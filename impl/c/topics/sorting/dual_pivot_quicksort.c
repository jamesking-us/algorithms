// Dual-pivot quicksort (Yaroslavskiy): two pivots split each range into three parts.
#include "algoviz/topic.h"

static void sort(AvArray *a, AvTracer *t, int lo, int hi) {
  av_enter_with(t, "sort", {"lo", av_int(lo)}, {"hi", av_int(hi)});
  av_array_range(a, "subarray", lo, hi);
  if (lo < hi) {
    // The pivots are p = a[lo] and q = a[hi], with p <= q. Throughout the loop:
    //   a[lo+1..lt-1] < p,  p <= a[lt..k-1] <= q,  a[k..gt] not examined yet,  a[gt+1..hi-1] > q.
    if (av_array_less(a, hi, lo)) {
      av_array_swap(a, lo, hi);
    }
    av_array_mark(a, lo, "pivot");
    av_array_mark(a, hi, "pivot");
    int lt = lo + 1;
    int k = lo + 1;
    int gt = hi - 1;
    av_array_pointer(a, "lt", lt);
    av_array_pointer(a, "gt", gt);
    while (k <= gt) {
      av_array_pointer(a, "k", k);
      if (av_array_less(a, k, lo)) {  // smaller than p: swap it to the left part
        av_array_swap(a, k, lt);
        lt++;
        av_array_pointer(a, "lt", lt);
      } else if (av_array_less(a, hi, k)) {  // larger than q: find a value from the right end that is not
        while (k < gt && av_array_less(a, hi, gt)) {
          gt--;
          av_array_pointer(a, "gt", gt);
        }
        av_array_swap(a, k, gt);
        gt--;
        av_array_pointer(a, "gt", gt);
        if (av_array_less(a, k, lo)) {  // the value that came back may belong on the left
          av_array_swap(a, k, lt);
          lt++;
          av_array_pointer(a, "lt", lt);
        }
      }
      k++;
    }
    av_array_pointer(a, "k", -1);
    av_array_pointer(a, "lt", -1);
    av_array_pointer(a, "gt", -1);
    lt--;
    gt++;
    av_array_swap(a, lo, lt);  // the pivots move between the parts, to their final places
    av_array_swap(a, hi, gt);
    av_array_mark(a, lo, "idle");
    av_array_mark(a, hi, "idle");
    av_array_mark(a, lt, "done");
    av_array_mark(a, gt, "done");
    sort(a, t, lo, lt - 1);
    sort(a, t, lt + 1, gt - 1);
    sort(a, t, gt + 1, hi);
  } else if (lo == hi) {
    av_array_mark(a, lo, "done");
  }
  av_exit(t);
}

static void dual_pivot_quicksort(AvArray *a, AvTracer *t) {
  sort(a, t, 0, av_array_size(a) - 1);
  av_array_range(a, "subarray", 0, -1);
}

static void run(const AvJson *input, AvTracer *t) {
  AvArray *a = av_array_json(t, "a", av_get(input, "values"));
  dual_pivot_quicksort(a, t);
}

ALGOVIZ_TOPIC("sorting/dual-pivot-quicksort", run);
