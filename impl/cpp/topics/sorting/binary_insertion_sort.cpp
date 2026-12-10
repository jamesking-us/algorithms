// Binary insertion sort: find each value's place in the sorted prefix by binary search, then shift to make room.
#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

void binary_insertion_sort(TracedArray& a, Tracer& t) {
  int n = a.size();
  int probes = 0;  // comparisons made by the binary searches
  int shifts = 0;  // values moved one place right
  int linear = 0;  // comparisons plain insertion sort would have made, for contrast
  for (int i = 1; i < n; ++i) {
    a.range("prefix", 0, i);  // a[0..i-1] is sorted; a[i] joins it
    a.pointer("key", i);
    // Binary search a[0..i-1] for the first value larger than a[i]: the new value goes just before it,
    // after any equal values, which keeps the sort stable.
    int lo = 0;
    int hi = i;
    while (lo < hi) {
      a.range("search", lo, hi - 1);
      int mid = lo + (hi - lo) / 2;
      a.pointer("mid", mid);
      ++probes;
      t.set("probes", probes);
      if (a.less(i, mid)) {
        hi = mid;
      } else {
        lo = mid + 1;
      }
    }
    a.pointer("mid", -1);
    a.range("search", 0, -1);
    linear += i - lo + (lo > 0 ? 1 : 0);  // one per larger value passed, and one to stop
    t.set("comparisons by scanning", linear);
    // Shift a[lo..i-1] one place right and drop the held value into the gap.
    if (lo < i) {
      int key = a.get(i);
      for (int j = i; j > lo; --j) {
        int moved = a.get(j - 1);
        a.set(j, moved);
        ++shifts;
      }
      t.set("shifts", shifts);
      a.set(lo, key);
    }
  }
  a.pointer("key", -1);
  a.range("prefix", 0, -1);
  for (int i = 0; i < n; ++i) {
    a.mark(i, "done");
  }
}

void run(const Json& input, Tracer& t) {
  TracedArray a = t.array("a", input["values"]);
  binary_insertion_sort(a, t);
}

ALGOVIZ_TOPIC("sorting/binary-insertion-sort", run)

}  // namespace
