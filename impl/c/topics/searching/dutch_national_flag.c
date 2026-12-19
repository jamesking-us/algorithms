// Dutch national flag: sort an array of 0s, 1s and 2s in one pass with three pointers.
#include "algoviz/topic.h"

// Rearrange a, whose values are 0, 1 and 2, into all 0s, then all 1s, then all 2s.
//
// a[0 .. low-1] holds 0s, a[low .. mid-1] holds 1s, a[mid .. high] is not yet looked at,
// and a[high+1 .. n-1] holds 2s.
static void three_way_partition(AvArray *a) {
  int low = 0;
  int mid = 0;
  int high = av_array_size(a) - 1;
  av_array_range(a, "unknown", mid, high);
  av_array_pointer(a, "low", low);
  av_array_pointer(a, "mid", mid);
  av_array_pointer(a, "high", high);
  while (mid <= high) {
    int value = av_array_get(a, mid);
    if (value == 0) {
      av_array_swap(a, low, mid);  // the 0 joins the 0s; the 1 it displaces moves to the end of the 1s
      av_array_mark(a, mid, "visited");
      av_array_mark(a, low, "done");
      low++;
      mid++;
      av_array_pointer(a, "low", low);
      av_array_pointer(a, "mid", mid);
    } else if (value == 1) {
      av_array_mark(a, mid, "visited");
      mid++;
      av_array_pointer(a, "mid", mid);
    } else {
      av_array_swap(a, mid, high);  // the 2 joins the 2s; what comes back is not yet looked at
      av_array_mark(a, high, "done");
      high--;
      av_array_pointer(a, "high", high);
    }
    av_array_range(a, "unknown", mid, high);
  }
}

static void run(const AvJson *input, AvTracer *t) {
  AvArray *a = av_array_json(t, "a", av_get(input, "values"));
  three_way_partition(a);
}

ALGOVIZ_TOPIC("searching/dutch-national-flag", run);
