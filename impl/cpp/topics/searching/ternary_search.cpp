// Ternary search: find the peak of values that rise and then fall.
#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// Return the index of the maximum of a unimodal array.
// The values must strictly increase up to the maximum and strictly decrease after it
// (either side may be empty). Requires a.size() >= 1.
int ternary_search(TracedArray& a) {
  int lo = 0;
  int hi = a.size() - 1;
  a.range("search", lo, hi);
  while (lo < hi) {
    int third = (hi - lo) / 3;
    int m1 = lo + third;
    int m2 = hi - third;
    a.pointer("m1", m1);
    a.pointer("m2", m2);
    if (a.less(m1, m2)) {
      lo = m1 + 1;  // still rising at m1: the peak is to its right
    } else {
      hi = m2 - 1;  // already falling at m2: the peak is to its left
    }
    a.range("search", lo, hi);
  }
  a.pointer("m1", -1);
  a.pointer("m2", -1);
  a.mark(lo, "path");
  return lo;
}

void run(const Json& input, Tracer& t) {
  TracedArray a = t.array("a", input["values"]);
  ternary_search(a);
}

ALGOVIZ_TOPIC("searching/ternary-search", run)

}  // namespace
