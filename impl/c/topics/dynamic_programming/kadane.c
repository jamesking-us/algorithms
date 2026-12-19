// Kadane's algorithm: the contiguous run of values with the largest sum, in one pass.
#include "algoviz/topic.h"

// a[lo..hi] sums to total.
typedef struct {
  int lo;
  int hi;
  int total;
} Window;

// Return the window with the largest sum of any non-empty run in a.
static Window max_subarray(AvArray *a, AvTracer *t) {
  av_array_pointer(a, "i", 0);
  int current = av_array_get(a, 0);  // the largest sum of a run that ends exactly at i
  int start = 0;  // where that run begins
  av_array_pointer(a, "start", start);
  av_set(t, "current sum", av_int(current));
  int best = current;
  int lo = 0;
  int hi = 0;
  av_array_range(a, "best window", lo, hi);
  av_set(t, "best sum", av_int(best));

  for (int i = 1; i < av_array_size(a); i++) {
    av_array_pointer(a, "i", i);
    int x = av_array_get(a, i);
    if (current < 0) {
      current = x;  // a run that sums to less than nothing is not worth extending
      start = i;
      av_array_pointer(a, "start", start);
    } else {
      current += x;
    }
    av_set(t, "current sum", av_int(current));
    if (current > best) {
      best = current;
      lo = start;
      hi = i;
      av_array_range(a, "best window", lo, hi);
      av_set(t, "best sum", av_int(best));
    }
  }
  return (Window){lo, hi, best};
}

static void run(const AvJson *input, AvTracer *t) {
  AvArray *a = av_array_json(t, "a", av_get(input, "values"));
  max_subarray(a, t);
}

ALGOVIZ_TOPIC("dynamic-programming/kadane", run);
