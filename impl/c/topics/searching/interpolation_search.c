// Interpolation search: guess where the target is from the values at the two ends.
#include "algoviz/topic.h"

// Return an index of target in the sorted array a, or -1 if it is absent.
static int interpolation_search(AvArray *a, AvTracer *t, int target) {
  av_set(t, "target", av_int(target));
  int lo = 0;
  int hi = av_array_size(a) - 1;
  av_array_range(a, "search", lo, hi);
  av_array_pointer(a, "lo", lo);
  av_array_pointer(a, "hi", hi);
  while (lo <= hi) {
    int low = av_array_get(a, lo);
    int high = av_array_get(a, hi);
    if (target < low || target > high) {
      break;
    }
    int probe;
    if (low == high) {
      probe = lo;  // every value left equals the target; also avoids dividing by zero
    } else {
      // The product can exceed the range of int, so it is computed in 64 bits.
      probe = lo + (int)av_floordiv((long long)(target - low) * (hi - lo), (long long)high - low);
    }
    av_array_pointer(a, "probe", probe);
    int value = av_array_get(a, probe);
    if (value == target) {
      av_array_mark(a, probe, "path");
      return probe;
    }
    if (value < target) {
      lo = probe + 1;
      av_array_pointer(a, "lo", lo);
    } else {
      hi = probe - 1;
      av_array_pointer(a, "hi", hi);
    }
    av_array_range(a, "search", lo, hi);
  }
  av_array_pointer(a, "probe", -1);
  av_note(t, "The target is outside the values that remain: it is not in the array");
  return -1;
}

static void run(const AvJson *input, AvTracer *t) {
  AvArray *a = av_array_json(t, "a", av_get(input, "values"));
  interpolation_search(a, t, (int)av_get_int(input, "target"));
}

ALGOVIZ_TOPIC("searching/interpolation-search", run);
