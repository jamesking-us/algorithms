// Heapsort: build a max-heap in the array, then repeatedly move its largest value to the end.
#include "algoviz/topic.h"

// Let a[i] sink until neither child is larger. The heap is a[0..n-1]; i's children are 2i+1 and 2i+2.
static void sift_down(AvArray *a, int i, int n) {
  while (2 * i + 1 < n) {
    int child = 2 * i + 1;
    if (child + 1 < n && av_array_less(a, child, child + 1)) {
      child++;  // the larger of the two children
    }
    if (!av_array_less(a, i, child)) {
      break;
    }
    av_array_swap(a, i, child);
    i = child;
  }
}

static void heapsort(AvArray *a, AvTracer *t) {
  int n = av_array_size(a);
  av_note(t, "Build a max-heap: sift down every parent, from the last one back to the root");
  av_array_range(a, "heap", 0, n - 1);
  for (int i = n / 2 - 1; i >= 0; i--) {
    sift_down(a, i, n);
  }
  av_note(t, "Repeat: swap the largest value to the end of the heap, shrink the heap, repair it");
  for (int end = n - 1; end > 0; end--) {
    av_array_swap(a, 0, end);
    av_array_mark(a, end, "done");
    av_array_range(a, "heap", 0, end - 1);
    sift_down(a, 0, end);
  }
  av_array_range(a, "heap", 0, -1);
  if (n > 0) {
    av_array_mark(a, 0, "done");
  }
}

static void run(const AvJson *input, AvTracer *t) {
  const AvJson *values = av_get(input, "values");
  AvArray *a = av_heap_array(t, "a", av_as_ints(values), av_len(values));
  heapsort(a, t);
}

ALGOVIZ_TOPIC("sorting/heapsort", run);
