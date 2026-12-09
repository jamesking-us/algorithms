// Introsort: quicksort that counts how deep it has gone and hands a range to heapsort when that is too deep.
#include <string>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

const int kSmall = 5;  // a range shorter than this is finished by insertion sort; libraries use 16 to 32

// The largest k with 2^k <= n, and 0 when n is 0.
int floor_log2(int n) {
  int k = 0;
  while (n > 1) {
    n /= 2;
    ++k;
  }
  return k;
}

// Let the heap's value i sink until neither child is larger. The heap is a[lo..lo+n-1], with its root at lo.
void sift_down(TracedArray& a, int lo, int i, int n) {
  while (2 * i + 1 < n) {
    int child = 2 * i + 1;
    if (child + 1 < n && a.less(lo + child, lo + child + 1)) {
      ++child;  // the larger of the two children
    }
    if (!a.less(lo + i, lo + child)) {
      break;
    }
    a.swap(lo + i, lo + child);
    i = child;
  }
}

// Sort a[lo..hi] in O(n log n) whatever its order: build a max-heap there, then move its largest to the end.
void heapsort(TracedArray& a, int lo, int hi) {
  int n = hi - lo + 1;
  a.range("heap", lo, hi);
  for (int i = n / 2 - 1; i >= 0; --i) {
    sift_down(a, lo, i, n);
  }
  for (int end = n - 1; end > 0; --end) {
    a.swap(lo, lo + end);
    a.mark(lo + end, "done");
    a.range("heap", lo, lo + end - 1);
    sift_down(a, lo, 0, end);
  }
  a.range("heap", 0, -1);
  a.mark(lo, "done");
}

// Sort a[lo..hi]: let each value in turn sink leftwards past the larger ones before it.
void insertion_sort(TracedArray& a, int lo, int hi) {
  for (int i = lo + 1; i <= hi; ++i) {
    int j = i;
    while (j > lo && a.less(j, j - 1)) {
      a.swap(j - 1, j);
      --j;
    }
  }
  for (int i = lo; i <= hi; ++i) {
    a.mark(i, "done");
  }
}

// Partition a[lo..hi] around the median of its first, middle and last values; return the pivot's index.
int partition(TracedArray& a, int lo, int hi) {
  int mid = lo + (hi - lo) / 2;
  // Put the three samples in order. Then a[lo] and a[hi] are already on the correct sides of the pivot, a[mid].
  if (a.less(mid, lo)) {
    a.swap(lo, mid);
  }
  if (a.less(hi, lo)) {
    a.swap(lo, hi);
  }
  if (a.less(hi, mid)) {
    a.swap(mid, hi);
  }
  a.swap(mid, hi - 1);  // park the pivot beside the last value while the rest is partitioned
  a.mark(hi - 1, "pivot");
  int i = lo + 1;
  for (int j = lo + 1; j < hi - 1; ++j) {
    if (a.less(j, hi - 1)) {
      a.swap(i, j);
      ++i;
    }
  }
  a.mark(hi - 1, "idle");
  a.swap(i, hi - 1);
  a.mark(i, "done");
  return i;
}

void sort(TracedArray& a, Tracer& t, int lo, int hi, int depth, int limit) {
  t.enter("sort", {{"lo", lo}, {"hi", hi}, {"depth", depth}});
  a.range("subarray", lo, hi);
  if (hi - lo + 1 < kSmall) {
    insertion_sort(a, lo, hi);
  } else if (depth == limit) {
    t.note("Depth " + std::to_string(depth) + " is the limit: quicksort stops here and heapsort finishes positions " +
           std::to_string(lo) + " to " + std::to_string(hi));
    heapsort(a, lo, hi);
  } else {
    int p = partition(a, lo, hi);
    sort(a, t, lo, p - 1, depth + 1, limit);
    sort(a, t, p + 1, hi, depth + 1, limit);
  }
  t.exit();
}

void introsort(TracedArray& a, Tracer& t) {
  int n = a.size();
  int limit = 2 * floor_log2(n);  // balanced quicksort needs about log2(n) levels; twice that means it is going badly
  t.set("depth limit", limit);
  sort(a, t, 0, n - 1, 0, limit);
  a.range("subarray", 0, -1);
}

void run(const Json& input, Tracer& t) {
  TracedArray a = t.array("a", input["values"]);
  introsort(a, t);
}

ALGOVIZ_TOPIC("sorting/introsort", run)

}  // namespace
