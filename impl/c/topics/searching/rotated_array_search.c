// Search in a rotated sorted array: binary search, deciding at each step which half is still in sorted order.
#include "algoviz/topic.h"

// Return the index of target in a, or -1 if it is absent.
// a is a rising array of distinct values that has been rotated: some prefix was moved to the end.
static int rotated_search(AvArray *a, AvTracer *t, int target) {
  av_set(t, "target", av_int(target));
  int lo = 0;
  int hi = av_array_size(a) - 1;
  av_array_range(a, "search", lo, hi);
  while (lo <= hi) {
    int old_lo = lo;
    int old_hi = hi;
    int mid = lo + (hi - lo) / 2;
    av_array_pointer(a, "mid", mid);
    int value = av_array_get(a, mid);
    if (value == target) {
      av_array_mark(a, mid, "path");
      av_array_range(a, "sorted half", 0, -1);
      return mid;
    }
    int first = av_array_get(a, lo);
    if (first <= value) {
      // a[lo..mid] rises: the break, if any, is to the right of mid.
      av_array_range(a, "sorted half", lo, mid);
      if (first <= target && target < value) {
        av_notef(t, "a[%d..%d] is sorted and %d <= %d < %d: keep the left half", lo, mid, first, target, value);
        hi = mid - 1;
      } else {
        av_notef(t, "a[%d..%d] is sorted but %d is not between %d and %d: keep the right half", lo, mid, target, first,
                 value);
        lo = mid + 1;
      }
    } else {
      // The break is in a[lo..mid], so a[mid..hi] rises.
      int last = av_array_get(a, hi);
      av_array_range(a, "sorted half", mid, hi);
      if (value < target && target <= last) {
        av_notef(t, "a[%d..%d] is sorted and %d < %d <= %d: keep the right half", mid, hi, value, target, last);
        lo = mid + 1;
      } else {
        av_notef(t, "a[%d..%d] is sorted but %d is not between %d and %d: keep the left half", mid, hi, target, value,
                 last);
        hi = mid - 1;
      }
    }
    for (int i = old_lo; i <= old_hi; ++i) {
      if (i < lo || i > hi) {
        av_array_mark(a, i, "rejected");
      }
    }
    av_array_range(a, "search", lo, hi);
  }
  av_array_pointer(a, "mid", -1);
  av_array_range(a, "sorted half", 0, -1);
  av_note(t, "The search range is empty: the target is not in the array");
  return -1;
}

static void run(const AvJson *input, AvTracer *t) {
  AvArray *a = av_array_json(t, "a", av_get(input, "values"));
  rotated_search(a, t, (int)av_get_int(input, "target"));
}

ALGOVIZ_TOPIC("searching/rotated-array-search", run);
