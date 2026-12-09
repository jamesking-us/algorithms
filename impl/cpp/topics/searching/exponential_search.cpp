// Exponential search: double a bound until it reaches the target, then binary search.
#include <algorithm>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// Return an index of target within a[lo .. hi], or -1 if it is absent.
int binary_search(TracedArray& a, Tracer& t, int target, int lo, int hi) {
  a.range("search", lo, hi);
  a.pointer("lo", lo);
  a.pointer("hi", hi);
  while (lo <= hi) {
    int mid = lo + (hi - lo) / 2;
    a.pointer("mid", mid);
    int value = a.get(mid);
    if (value == target) {
      a.mark(mid, "path");
      return mid;
    }
    if (value < target) {
      lo = mid + 1;
      a.pointer("lo", lo);
    } else {
      hi = mid - 1;
      a.pointer("hi", hi);
    }
    a.range("search", lo, hi);
  }
  a.pointer("mid", -1);
  t.note("The search range is empty: the target is not in the array");
  return -1;
}

// Return an index of target in the sorted array a, or -1 if it is absent.
int exponential_search(TracedArray& a, Tracer& t, int target) {
  t.set("target", target);
  int n = a.size();
  int bound = 1;
  a.pointer("bound", bound);
  while (bound < n && a.get(bound) < target) {
    bound *= 2;
    a.pointer("bound", bound);
  }
  a.pointer("bound", -1);
  return binary_search(a, t, target, bound / 2, std::min(bound, n - 1));
}

void run(const Json& input, Tracer& t) {
  TracedArray a = t.array("a", input["values"]);
  exponential_search(a, t, static_cast<int>(input["target"].as_int()));
}

ALGOVIZ_TOPIC("searching/exponential-search", run)

}  // namespace
