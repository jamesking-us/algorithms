// Monotonic queue: a deque of positions whose values decrease from front to back. It gives the
// maximum of every window of k consecutive values in one pass, at a constant cost per value on average.
#include "algoviz/topic.h"

// Write the maximum of values[s..s+k-1] into maximum[s] for every start s.
//
// The deque holds, in deque[front..back-1], positions inside the window whose values decrease
// from front to back. Each one is the maximum of some window still to come; a value that is beaten
// by a newer one to its right never can be, so it leaves from the back. The front is therefore the
// maximum of the current window, and it leaves once the window has slid past it.
static void sliding_maximum(AvArray *values, int k, AvArray *deque, AvArray *maximum) {
  int front = 0;  // deque[front] is the position of the current maximum
  int back = 0;   // one past the last position in the deque
  for (int i = 0; i < av_array_size(values); i++) {
    av_array_range(values, "window", i - k + 1 > 0 ? i - k + 1 : 0, i);
    // The window lost position i - k: if that was the front, it goes.
    if (front < back) {
      int first = av_array_get(deque, front);
      if (first <= i - k) {
        av_array_mark(values, first, "idle");
        front++;
        av_array_range(deque, "deque", front, back - 1);
      }
    }
    // Values not greater than the new one can never be a maximum again.
    while (front < back) {
      int last = av_array_get(deque, back - 1);
      if (av_array_less(values, i, last)) {
        break;
      }
      av_array_mark(values, last, "rejected");
      back--;
      av_array_range(deque, "deque", front, back - 1);
    }
    av_array_set(deque, back, i);
    back++;
    av_array_range(deque, "deque", front, back - 1);
    av_array_mark(values, i, "frontier");
    if (i >= k - 1) {
      int first = av_array_get(deque, front);
      int best = av_array_get(values, first);
      av_array_set(maximum, i - k + 1, best);
    }
  }
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "frontier", "In the deque");
  av_legend(t, "rejected", "Beaten");
  int k = (int)av_get_int(input, "k");
  const AvJson *json = av_get(input, "values");
  int n = av_len(json);
  AvArray *array = av_array(t, "values", av_as_ints(json), n);
  AvArray *deque = av_array(t, "deque", AV_NEW(int, n), n);  // each position enters once
  av_array_extent(deque, 0, n);
  int windows = n - k + 1 > 0 ? n - k + 1 : 0;
  AvArray *maximum = av_array(t, "maximum", AV_NEW(int, windows), windows);
  av_array_extent(maximum, 0, windows);
  av_set(t, "k", av_int(k));
  sliding_maximum(array, k, deque, maximum);
}

ALGOVIZ_TOPIC("linear/monotonic-queue", run);
