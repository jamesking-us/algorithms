// Batcher's odd-even mergesort: a sorting network. Layer by layer it compares fixed pairs of positions,
// whatever the values are, merging sorted runs of length 1, 2, 4, ... into runs twice as long.
#include <algorithm>
#include <string>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// One comparator, for i < j: put the smaller of a[i] and a[j] first.
void compare_exchange(TracedArray& a, int i, int j) {
  if (a.less(j, i)) {
    a.swap(i, j);
  }
}

// Sort a, whose length must be a power of two.
void odd_even_mergesort(TracedArray& a, Tracer& t) {
  int n = a.size();
  int stages = 0;  // log2(n)
  while ((2 << stages) <= n) {
    ++stages;
  }
  t.set("comparators", ((stages * stages - stages + 4) << stages) / 4 - 1);  // depends on n alone
  for (int width = 1; width < n; width *= 2) {
    // Merge neighbouring sorted runs of length `width` into sorted runs of length 2 * width.
    for (int gap = width; gap >= 1; gap /= 2) {
      // One layer: every comparator joins positions `gap` apart, and no two share a position,
      // so a circuit could do them all at once.
      if (gap == width) {
        t.note("Merge runs of " + std::to_string(width) + " into runs of " + std::to_string(2 * width) +
               ": first compare each value with the one " + std::to_string(gap) + " further on");
      } else {
        t.note("Next layer: compare values " + std::to_string(gap) + " apart; the first and last " +
               std::to_string(gap) + " of each run of " + std::to_string(2 * width) + " sit it out");
      }
      int block = -1;
      for (int start = gap % width; start < n - gap; start += 2 * gap) {
        for (int i = 0; i < std::min(gap, n - start - gap); ++i) {
          int lo = start + i;
          int hi = start + i + gap;
          if (lo / (2 * width) == hi / (2 * width)) {  // both inside the same pair of runs
            if (block != lo / (2 * width)) {
              block = lo / (2 * width);
              a.range("merge", block * 2 * width, block * 2 * width + 2 * width - 1);
            }
            compare_exchange(a, lo, hi);
          }
        }
      }
    }
  }
  if (n > 1) {
    a.range("merge", 0, -1);
  }
  for (int i = 0; i < n; ++i) {
    a.mark(i, "done");
  }
}

void run(const Json& input, Tracer& t) {
  TracedArray a = t.array("a", input["values"]);
  odd_even_mergesort(a, t);
}

ALGOVIZ_TOPIC("sorting/batcher-odd-even-mergesort", run)

}  // namespace
