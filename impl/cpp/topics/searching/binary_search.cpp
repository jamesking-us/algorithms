// Binary search: halve a sorted range until the target is found or nothing is left.
#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// Return an index of target in the sorted array a, or -1 if it is absent.
int binary_search(TracedArray& a, Tracer& t, int target) {
  t.set("target", target);
  int lo = 0;
  int hi = a.size() - 1;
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

void run(const Json& input, Tracer& t) {
  TracedArray a = t.array("a", input["values"]);
  binary_search(a, t, static_cast<int>(input["target"].as_int()));
}

ALGOVIZ_TOPIC("searching/binary-search", run)

}  // namespace
