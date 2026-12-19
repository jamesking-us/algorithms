// Fibonacci search: split a sorted range at Fibonacci numbers, using only addition and subtraction.
#include "algoviz/topic.h"

static int min_int(int a, int b) { return a < b ? a : b; }

static void show(AvTracer *t, int fib, int fib1, int fib2) {
  av_set(t, "fib", av_int(fib));
  av_set(t, "fib1", av_int(fib1));
  av_set(t, "fib2", av_int(fib2));
}

// Return an index of target in the sorted array a, or -1 if it is absent.
//
// fib, fib1 and fib2 are three consecutive Fibonacci numbers, fib = fib1 + fib2. The part
// still to search starts after `offset` and is fib long (it may run past the end).
static int fibonacci_search(AvArray *a, AvTracer *t, int target) {
  av_set(t, "target", av_int(target));
  int n = av_array_size(a);
  int fib2 = 0;
  int fib1 = 1;
  int fib = fib2 + fib1;
  while (fib < n) {  // the smallest Fibonacci number that is at least n
    fib2 = fib1;
    fib1 = fib;
    fib = fib2 + fib1;
  }
  show(t, fib, fib1, fib2);
  int offset = -1;
  av_array_range(a, "search", 0, n - 1);

  while (fib > 1) {
    int i = min_int(offset + fib2, n - 1);  // the probe: fib2 places into the range
    av_array_pointer(a, "probe", i);
    int value = av_array_get(a, i);
    if (value == target) {
      av_array_mark(a, i, "path");
      return i;
    }
    if (value < target) {
      // Keep the right part, fib1 long: step all three down by one.
      fib = fib1;
      fib1 = fib2;
      fib2 = fib - fib1;
      offset = i;
      av_array_pointer(a, "offset", offset);
    } else {
      // Keep the left part, fib2 long: step all three down by two.
      fib = fib2;
      fib1 = fib1 - fib2;
      fib2 = fib - fib1;
    }
    show(t, fib, fib1, fib2);
    av_array_range(a, "search", offset + 1, min_int(offset + fib, n - 1));
  }

  // One element may be left, just after offset.
  if (fib1 == 1 && offset + 1 < n) {
    av_array_pointer(a, "probe", offset + 1);
    if (av_array_get(a, offset + 1) == target) {
      av_array_mark(a, offset + 1, "path");
      return offset + 1;
    }
  }
  av_array_pointer(a, "probe", -1);
  av_array_range(a, "search", 1, 0);
  av_note(t, "Nothing is left to search: the target is not in the array");
  return -1;
}

static void run(const AvJson *input, AvTracer *t) {
  AvArray *a = av_array_json(t, "a", av_get(input, "values"));
  fibonacci_search(a, t, (int)av_get_int(input, "target"));
}

ALGOVIZ_TOPIC("searching/fibonacci-search", run);
