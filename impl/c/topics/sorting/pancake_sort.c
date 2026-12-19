// Pancake sort: sort using only prefix reversals ("flips"), bringing the largest value to the top and then to the bottom.
#include "algoviz/topic.h"

// Reverse a[0..k], the only move allowed: a spatula under pancake k turns over everything above it.
static void flip(AvArray *a, int k) {
  av_array_range(a, "flip", 0, k);
  int i = 0;
  int j = k;
  while (i < j) {
    av_array_swap(a, i, j);
    i++;
    j--;
  }
  av_array_range(a, "flip", 0, -1);
}

static void pancake_sort(AvArray *a, AvTracer *t) {
  int flips = 0;
  av_set(t, "flips", av_int(flips));
  for (int size = av_array_size(a); size > 1; size--) {  // a[size..] is sorted and final
    av_array_range(a, "stack", 0, size - 1);
    int largest = 0;
    av_array_pointer(a, "largest", largest);
    for (int i = 1; i < size; i++) {
      if (av_array_less(a, largest, i)) {
        largest = i;
        av_array_pointer(a, "largest", largest);
      }
    }
    av_array_pointer(a, "largest", -1);
    if (largest != size - 1) {
      if (largest != 0) {
        flip(a, largest);  // the largest value to the front...
        flips++;
        av_set(t, "flips", av_int(flips));
      }
      flip(a, size - 1);  // ...and from there to the end of the stack
      flips++;
      av_set(t, "flips", av_int(flips));
    }
    av_array_mark(a, size - 1, "done");
  }
  av_array_range(a, "stack", 0, -1);
  if (av_array_size(a) > 0) {
    av_array_mark(a, 0, "done");
  }
}

static void run(const AvJson *input, AvTracer *t) {
  AvArray *a = av_array_json(t, "a", av_get(input, "values"));
  pancake_sort(a, t);
}

ALGOVIZ_TOPIC("sorting/pancake-sort", run);
