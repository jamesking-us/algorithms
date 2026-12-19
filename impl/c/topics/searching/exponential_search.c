// Exponential search: double a bound until it reaches the target, then binary search.
#include "algoviz/topic.h"

// Return an index of target within a[lo .. hi], or -1 if it is absent.
static int binary_search(AvArray *a, AvTracer *t, int target, int lo, int hi) {
  av_array_range(a, "search", lo, hi);
  av_array_pointer(a, "lo", lo);
  av_array_pointer(a, "hi", hi);
  while (lo <= hi) {
    int mid = lo + (hi - lo) / 2;
    av_array_pointer(a, "mid", mid);
    int value = av_array_get(a, mid);
    if (value == target) {
      av_array_mark(a, mid, "path");
      return mid;
    }
    if (value < target) {
      lo = mid + 1;
      av_array_pointer(a, "lo", lo);
    } else {
      hi = mid - 1;
      av_array_pointer(a, "hi", hi);
    }
    av_array_range(a, "search", lo, hi);
  }
  av_array_pointer(a, "mid", -1);
  av_note(t, "The search range is empty: the target is not in the array");
  return -1;
}

// Return an index of target in the sorted array a, or -1 if it is absent.
static int exponential_search(AvArray *a, AvTracer *t, int target) {
  av_set(t, "target", av_int(target));
  int n = av_array_size(a);
  int bound = 1;
  av_array_pointer(a, "bound", bound);
  while (bound < n && av_array_get(a, bound) < target) {
    bound *= 2;
    av_array_pointer(a, "bound", bound);
  }
  av_array_pointer(a, "bound", -1);
  return binary_search(a, t, target, bound / 2, bound < n - 1 ? bound : n - 1);
}

static void run(const AvJson *input, AvTracer *t) {
  AvArray *a = av_array_json(t, "a", av_get(input, "values"));
  exponential_search(a, t, (int)av_get_int(input, "target"));
}

ALGOVIZ_TOPIC("searching/exponential-search", run);
