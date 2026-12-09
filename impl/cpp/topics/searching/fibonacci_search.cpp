// Fibonacci search: split a sorted range at Fibonacci numbers, using only addition and subtraction.
#include <algorithm>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

void show(Tracer& t, int fib, int fib1, int fib2) {
  t.set("fib", fib);
  t.set("fib1", fib1);
  t.set("fib2", fib2);
}

// Return an index of target in the sorted array a, or -1 if it is absent.
//
// fib, fib1 and fib2 are three consecutive Fibonacci numbers, fib = fib1 + fib2. The part
// still to search starts after `offset` and is fib long (it may run past the end).
int fibonacci_search(TracedArray& a, Tracer& t, int target) {
  t.set("target", target);
  int n = a.size();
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
  a.range("search", 0, n - 1);

  while (fib > 1) {
    int i = std::min(offset + fib2, n - 1);  // the probe: fib2 places into the range
    a.pointer("probe", i);
    int value = a.get(i);
    if (value == target) {
      a.mark(i, "path");
      return i;
    }
    if (value < target) {
      // Keep the right part, fib1 long: step all three down by one.
      fib = fib1;
      fib1 = fib2;
      fib2 = fib - fib1;
      offset = i;
      a.pointer("offset", offset);
    } else {
      // Keep the left part, fib2 long: step all three down by two.
      fib = fib2;
      fib1 = fib1 - fib2;
      fib2 = fib - fib1;
    }
    show(t, fib, fib1, fib2);
    a.range("search", offset + 1, std::min(offset + fib, n - 1));
  }

  // One element may be left, just after offset.
  if (fib1 == 1 && offset + 1 < n) {
    a.pointer("probe", offset + 1);
    if (a.get(offset + 1) == target) {
      a.mark(offset + 1, "path");
      return offset + 1;
    }
  }
  a.pointer("probe", -1);
  a.range("search", 1, 0);
  t.note("Nothing is left to search: the target is not in the array");
  return -1;
}

void run(const Json& input, Tracer& t) {
  TracedArray a = t.array("a", input["values"]);
  fibonacci_search(a, t, static_cast<int>(input["target"].as_int()));
}

ALGOVIZ_TOPIC("searching/fibonacci-search", run)

}  // namespace
