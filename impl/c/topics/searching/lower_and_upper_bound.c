// Lower and upper bound: where a run of equal values starts and ends in a sorted array.
#include "algoviz/topic.h"

// Return the first index whose value is not less than target (a.size() if none).
static int lower_bound(AvArray *a, int target) {
  int lo = 0;
  int hi = av_array_size(a);
  av_array_range(a, "search", lo, hi - 1);
  av_array_pointer(a, "lo", lo);
  av_array_pointer(a, "hi", hi);
  while (lo < hi) {
    int mid = lo + (hi - lo) / 2;
    av_array_pointer(a, "mid", mid);
    if (av_array_get(a, mid) < target) {
      lo = mid + 1;
      av_array_pointer(a, "lo", lo);
    } else {
      hi = mid;
      av_array_pointer(a, "hi", hi);
    }
    av_array_range(a, "search", lo, hi - 1);
  }
  av_array_pointer(a, "mid", -1);
  return lo;
}

// Return the first index whose value is greater than target (a.size() if none).
static int upper_bound(AvArray *a, int target) {
  int lo = 0;
  int hi = av_array_size(a);
  av_array_range(a, "search", lo, hi - 1);
  av_array_pointer(a, "lo", lo);
  av_array_pointer(a, "hi", hi);
  while (lo < hi) {
    int mid = lo + (hi - lo) / 2;
    av_array_pointer(a, "mid", mid);
    if (av_array_get(a, mid) <= target) {
      lo = mid + 1;
      av_array_pointer(a, "lo", lo);
    } else {
      hi = mid;
      av_array_pointer(a, "hi", hi);
    }
    av_array_range(a, "search", lo, hi - 1);
  }
  av_array_pointer(a, "mid", -1);
  return lo;
}

typedef struct {
  int lower;
  int upper;
} Bounds;

// Return {lower, upper}: the values equal to target are exactly a[lower .. upper-1].
static Bounds equal_range(AvArray *a, AvTracer *t, int target) {
  av_set(t, "target", av_int(target));
  av_note(t, "Lower bound: find the first value that is not less than the target");
  int lower = lower_bound(a, target);
  av_array_pointer(a, "lower", lower);
  av_note(t, "Upper bound: find the first value that is greater than the target");
  int upper = upper_bound(a, target);
  av_array_pointer(a, "upper", upper);
  av_array_pointer(a, "lo", -1);
  av_array_pointer(a, "hi", -1);
  av_set(t, "count", av_int(upper - lower));
  for (int i = lower; i < upper; i++) {
    av_array_mark(a, i, "path");
  }
  if (lower == upper) {
    av_note(t, "The target is absent: both bounds are the position where it would be inserted");
  }
  return (Bounds){lower, upper};
}

static void run(const AvJson *input, AvTracer *t) {
  AvArray *a = av_array_json(t, "a", av_get(input, "values"));
  equal_range(a, t, (int)av_get_int(input, "target"));
}

ALGOVIZ_TOPIC("searching/lower-and-upper-bound", run);
