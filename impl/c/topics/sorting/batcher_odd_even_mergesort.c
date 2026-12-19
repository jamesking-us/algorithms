// Batcher's odd-even mergesort: a sorting network. Layer by layer it compares fixed pairs of positions,
// whatever the values are, merging sorted runs of length 1, 2, 4, ... into runs twice as long.
#include "algoviz/topic.h"

// One comparator, for i < j: put the smaller of a[i] and a[j] first.
static void compare_exchange(AvArray *a, int i, int j) {
  if (av_array_less(a, j, i)) {
    av_array_swap(a, i, j);
  }
}

// Sort a, whose length must be a power of two.
static void odd_even_mergesort(AvArray *a, AvTracer *t) {
  int n = av_array_size(a);
  int stages = 0;  // log2(n)
  while ((2 << stages) <= n) {
    stages++;
  }
  av_set(t, "comparators", av_int(((stages * stages - stages + 4) << stages) / 4 - 1));  // depends on n alone
  for (int width = 1; width < n; width *= 2) {
    // Merge neighbouring sorted runs of length `width` into sorted runs of length 2 * width.
    for (int gap = width; gap >= 1; gap /= 2) {
      // One layer: every comparator joins positions `gap` apart, and no two share a position,
      // so a circuit could do them all at once.
      if (gap == width) {
        av_notef(t, "Merge runs of %d into runs of %d: first compare each value with the one %d further on", width,
                 2 * width, gap);
      } else {
        av_notef(t, "Next layer: compare values %d apart; the first and last %d of each run of %d sit it out", gap, gap,
                 2 * width);
      }
      int block = -1;
      for (int start = gap % width; start < n - gap; start += 2 * gap) {
        int count = gap < n - start - gap ? gap : n - start - gap;
        for (int i = 0; i < count; i++) {
          int lo = start + i;
          int hi = start + i + gap;
          if (lo / (2 * width) == hi / (2 * width)) {  // both inside the same pair of runs
            if (block != lo / (2 * width)) {
              block = lo / (2 * width);
              av_array_range(a, "merge", block * 2 * width, block * 2 * width + 2 * width - 1);
            }
            compare_exchange(a, lo, hi);
          }
        }
      }
    }
  }
  if (n > 1) {
    av_array_range(a, "merge", 0, -1);
  }
  for (int i = 0; i < n; i++) {
    av_array_mark(a, i, "done");
  }
}

static void run(const AvJson *input, AvTracer *t) {
  AvArray *a = av_array_json(t, "a", av_get(input, "values"));
  odd_even_mergesort(a, t);
}

ALGOVIZ_TOPIC("sorting/batcher-odd-even-mergesort", run);
