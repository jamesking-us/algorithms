// Binary insertion sort: find each value's place in the sorted prefix by binary search, then shift to make room.
#include "algoviz/topic.h"

static void binary_insertion_sort(AvArray *a, AvTracer *t) {
  int n = av_array_size(a);
  int probes = 0;  // comparisons made by the binary searches
  int shifts = 0;  // values moved one place right
  int linear = 0;  // comparisons plain insertion sort would have made, for contrast
  for (int i = 1; i < n; i++) {
    av_array_range(a, "prefix", 0, i);  // a[0..i-1] is sorted; a[i] joins it
    av_array_pointer(a, "key", i);
    // Binary search a[0..i-1] for the first value larger than a[i]: the new value goes just before it,
    // after any equal values, which keeps the sort stable.
    int lo = 0;
    int hi = i;
    while (lo < hi) {
      av_array_range(a, "search", lo, hi - 1);
      int mid = lo + (hi - lo) / 2;
      av_array_pointer(a, "mid", mid);
      probes++;
      av_set(t, "probes", av_int(probes));
      if (av_array_less(a, i, mid)) {
        hi = mid;
      } else {
        lo = mid + 1;
      }
    }
    av_array_pointer(a, "mid", -1);
    av_array_range(a, "search", 0, -1);
    linear += i - lo + (lo > 0 ? 1 : 0);  // one per larger value passed, and one to stop
    av_set(t, "comparisons by scanning", av_int(linear));
    // Shift a[lo..i-1] one place right and drop the held value into the gap.
    if (lo < i) {
      int key = av_array_get(a, i);
      for (int j = i; j > lo; j--) {
        int moved = av_array_get(a, j - 1);
        av_array_set(a, j, moved);
        shifts++;
      }
      av_set(t, "shifts", av_int(shifts));
      av_array_set(a, lo, key);
    }
  }
  av_array_pointer(a, "key", -1);
  av_array_range(a, "prefix", 0, -1);
  for (int i = 0; i < n; i++) {
    av_array_mark(a, i, "done");
  }
}

static void run(const AvJson *input, AvTracer *t) {
  AvArray *a = av_array_json(t, "a", av_get(input, "values"));
  binary_insertion_sort(a, t);
}

ALGOVIZ_TOPIC("sorting/binary-insertion-sort", run);
