// Quicksort with Lomuto partitioning (last element as pivot).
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

void sort(TracedArray& a, Tracer& t, int lo, int hi) {
  t.enter("sort", {{"lo", lo}, {"hi", hi}});
  a.range("subarray", lo, hi);
  if (lo < hi) {
    int p = partition(a, lo, hi);
    sort(a, t, lo, p - 1);
    sort(a, t, p + 1, hi);
  } else if (lo == hi) {
    a.mark(lo, "done");
  }
  t.exit();
}

void quicksort(TracedArray& a, Tracer& t) {
  sort(a, t, 0, a.size() - 1);
}

void run(const Json& input, Tracer& t) {
  TracedArray a = t.array("a", input["values"]);
  quicksort(a, t);
}

ALGOVIZ_TOPIC("sorting/quicksort", run)

}  // namespace
