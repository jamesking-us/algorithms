// Quickselect: the value that sorting would put at index k, without sorting everything.
#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// Move everything smaller than the pivot to its left; return the pivot's index.
int partition(TracedArray& a, int lo, int hi) {
  a.mark(hi, "pivot");
  int i = lo;
  for (int j = lo; j < hi; ++j) {
    if (a.less(j, hi)) {
      a.swap(i, j);
      ++i;
    }
  }
  a.swap(i, hi);
  a.mark(i, "done");
  return i;
}

// Return the k-th smallest value, counting from k = 0 for the minimum.
// Rearranges a so that the answer is at index k. Requires 0 <= k < a.size().
int quickselect(TracedArray& a, Tracer& t, int k) {
  t.set("k", k);
  a.pointer("k", k);
  int lo = 0;
  int hi = a.size() - 1;
  while (lo < hi) {
    a.range("search", lo, hi);
    int p = partition(a, lo, hi);
    if (p == k) {
      break;
    }
    if (k < p) {
      hi = p - 1;
    } else {
      lo = p + 1;
    }
  }
  a.range("search", k, k);
  int answer = a.get(k);
  a.mark(k, "path");
  return answer;
}

void run(const Json& input, Tracer& t) {
  TracedArray a = t.array("a", input["values"]);
  quickselect(a, t, static_cast<int>(input["k"].as_int()));
}

ALGOVIZ_TOPIC("searching/quickselect", run)

}  // namespace
