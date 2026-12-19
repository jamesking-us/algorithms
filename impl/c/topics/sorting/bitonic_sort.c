// Bitonic sort: a sorting network. It compares the same pairs of positions in the same order whatever the values are.
#include "algoviz/topic.h"

// One comparator, for i < j: put the smaller of a[i] and a[j] first if rising, the larger first if not.
static void compare_exchange(AvArray *a, int i, int j, bool rising) {
  if (rising) {
    if (av_array_less(a, j, i)) {
      av_array_swap(a, i, j);
    }
  } else {
    if (av_array_less(a, i, j)) {
      av_array_swap(a, i, j);
    }
  }
}

// Sort a[lo..lo+size-1], which rises and then falls (or falls and then rises), into the given order.
static void bitonic_merge(AvArray *a, int lo, int size, bool rising) {
  av_array_range(a, "bitonic sequence", lo, lo + size - 1);
  for (int half = size / 2; half >= 1; half /= 2) {
    // Compare each value with the one `half` further on. Afterwards each stretch of `half` values is
    // bitonic again, and no value is on the wrong side of the boundary between two stretches.
    for (int start = lo; start < lo + size; start += 2 * half) {
      for (int i = start; i < start + half; i++) {
        compare_exchange(a, i, i + half, rising);
      }
    }
  }
}

// Sort a, whose length must be a power of two.
static void bitonic_sort(AvArray *a, AvTracer *t) {
  int n = av_array_size(a);
  int stages = 0;  // log2(n)
  while ((2 << stages) <= n) {
    stages++;
  }
  av_set(t, "comparators", av_int(n * stages * (stages + 1) / 4));  // the size of the network: it depends on n alone
  int size = 2;
  for (int stage = 1; stage <= stages; stage++) {
    if (size < n) {
      av_notef(t, "Stage %d: merge bitonic sequences of length %d, into rising and falling order in turn", stage, size);
    } else {
      av_notef(t, "Stage %d: merge the bitonic sequence of length %d into rising order", stage, size);
    }
    for (int lo = 0; lo < n; lo += size) {
      // Neighbouring blocks are sorted in opposite directions, so that together they rise and
      // then fall: a bitonic sequence for the next stage. The last stage has one block, rising.
      bitonic_merge(a, lo, size, lo / size % 2 == 0);
    }
    size *= 2;
  }
  if (n > 1) {
    av_array_range(a, "bitonic sequence", 0, -1);
  }
  for (int i = 0; i < n; i++) {
    av_array_mark(a, i, "done");
  }
}

static void run(const AvJson *input, AvTracer *t) {
  AvArray *a = av_array_json(t, "a", av_get(input, "values"));
  bitonic_sort(a, t);
}

ALGOVIZ_TOPIC("sorting/bitonic-sort", run);
