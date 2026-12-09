// Bitonic sort: a sorting network. It compares the same pairs of positions in the same order whatever the values are.
#include <string>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// One comparator, for i < j: put the smaller of a[i] and a[j] first if rising, the larger first if not.
void compare_exchange(TracedArray& a, int i, int j, bool rising) {
  if (rising) {
    if (a.less(j, i)) {
      a.swap(i, j);
    }
  } else {
    if (a.less(i, j)) {
      a.swap(i, j);
    }
  }
}

// Sort a[lo..lo+size-1], which rises and then falls (or falls and then rises), into the given order.
void bitonic_merge(TracedArray& a, int lo, int size, bool rising) {
  a.range("bitonic sequence", lo, lo + size - 1);
  for (int half = size / 2; half >= 1; half /= 2) {
    // Compare each value with the one `half` further on. Afterwards each stretch of `half` values is
    // bitonic again, and no value is on the wrong side of the boundary between two stretches.
    for (int start = lo; start < lo + size; start += 2 * half) {
      for (int i = start; i < start + half; ++i) {
        compare_exchange(a, i, i + half, rising);
      }
    }
  }
}

// Sort a, whose length must be a power of two.
void bitonic_sort(TracedArray& a, Tracer& t) {
  int n = a.size();
  int stages = 0;  // log2(n)
  while ((2 << stages) <= n) {
    ++stages;
  }
  t.set("comparators", n * stages * (stages + 1) / 4);  // the size of the network: it depends on n alone
  int size = 2;
  for (int stage = 1; stage <= stages; ++stage) {
    if (size < n) {
      t.note("Stage " + std::to_string(stage) + ": merge bitonic sequences of length " + std::to_string(size) +
             ", into rising and falling order in turn");
    } else {
      t.note("Stage " + std::to_string(stage) + ": merge the bitonic sequence of length " + std::to_string(size) +
             " into rising order");
    }
    for (int lo = 0; lo < n; lo += size) {
      // Neighbouring blocks are sorted in opposite directions, so that together they rise and
      // then fall: a bitonic sequence for the next stage. The last stage has one block, rising.
      bitonic_merge(a, lo, size, lo / size % 2 == 0);
    }
    size *= 2;
  }
  if (n > 1) {
    a.range("bitonic sequence", 0, -1);
  }
  for (int i = 0; i < n; ++i) {
    a.mark(i, "done");
  }
}

void run(const Json& input, Tracer& t) {
  TracedArray a = t.array("a", input["values"]);
  bitonic_sort(a, t);
}

ALGOVIZ_TOPIC("sorting/bitonic-sort", run)

}  // namespace
