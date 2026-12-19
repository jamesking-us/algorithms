// Introsort: quicksort that counts how deep it has gone and hands a range to heapsort when that is too deep.
#include "algoviz/topic.h"

enum { SMALL = 5 };  // a range shorter than this is finished by insertion sort; libraries use 16 to 32

// The largest k with 2^k <= n, and 0 when n is 0.
static int floor_log2(int n) {
  int k = 0;
  while (n > 1) {
    n /= 2;
    k++;
  }
  return k;
}

// Let the heap's value i sink until neither child is larger. The heap is a[lo..lo+n-1], with its root at lo.
static void sift_down(AvArray *a, int lo, int i, int n) {
  while (2 * i + 1 < n) {
    int child = 2 * i + 1;
    if (child + 1 < n && av_array_less(a, lo + child, lo + child + 1)) {
      child++;  // the larger of the two children
    }
    if (!av_array_less(a, lo + i, lo + child)) {
      break;
    }
    av_array_swap(a, lo + i, lo + child);
    i = child;
  }
}

// Sort a[lo..hi] in O(n log n) whatever its order: build a max-heap there, then move its largest to the end.
static void heapsort(AvArray *a, int lo, int hi) {
  int n = hi - lo + 1;
  av_array_range(a, "heap", lo, hi);
  for (int i = n / 2 - 1; i >= 0; i--) {
    sift_down(a, lo, i, n);
  }
  for (int end = n - 1; end > 0; end--) {
    av_array_swap(a, lo, lo + end);
    av_array_mark(a, lo + end, "done");
    av_array_range(a, "heap", lo, lo + end - 1);
    sift_down(a, lo, 0, end);
  }
  av_array_range(a, "heap", 0, -1);
  av_array_mark(a, lo, "done");
}

// Sort a[lo..hi]: let each value in turn sink leftwards past the larger ones before it.
static void insertion_sort(AvArray *a, int lo, int hi) {
  for (int i = lo + 1; i <= hi; i++) {
    int j = i;
    while (j > lo && av_array_less(a, j, j - 1)) {
      av_array_swap(a, j - 1, j);
      j--;
    }
  }
  for (int i = lo; i <= hi; i++) {
    av_array_mark(a, i, "done");
  }
}

// Partition a[lo..hi] around the median of its first, middle and last values; return the pivot's index.
static int partition(AvArray *a, int lo, int hi) {
  int mid = lo + (hi - lo) / 2;
  // Put the three samples in order. Then a[lo] and a[hi] are already on the correct sides of the pivot, a[mid].
  if (av_array_less(a, mid, lo)) {
    av_array_swap(a, lo, mid);
  }
  if (av_array_less(a, hi, lo)) {
    av_array_swap(a, lo, hi);
  }
  if (av_array_less(a, hi, mid)) {
    av_array_swap(a, mid, hi);
  }
  av_array_swap(a, mid, hi - 1);  // park the pivot beside the last value while the rest is partitioned
  av_array_mark(a, hi - 1, "pivot");
  int i = lo + 1;
  for (int j = lo + 1; j < hi - 1; j++) {
    if (av_array_less(a, j, hi - 1)) {
      av_array_swap(a, i, j);
      i++;
    }
  }
  av_array_mark(a, hi - 1, "idle");
  av_array_swap(a, i, hi - 1);
  av_array_mark(a, i, "done");
  return i;
}

static void sort(AvArray *a, AvTracer *t, int lo, int hi, int depth, int limit) {
  av_enter_with(t, "sort", {"lo", av_int(lo)}, {"hi", av_int(hi)}, {"depth", av_int(depth)});
  av_array_range(a, "subarray", lo, hi);
  if (hi - lo + 1 < SMALL) {
    insertion_sort(a, lo, hi);
  } else if (depth == limit) {
    av_notef(t, "Depth %d is the limit: quicksort stops here and heapsort finishes positions %d to %d", depth, lo, hi);
    heapsort(a, lo, hi);
  } else {
    int p = partition(a, lo, hi);
    sort(a, t, lo, p - 1, depth + 1, limit);
    sort(a, t, p + 1, hi, depth + 1, limit);
  }
  av_exit(t);
}

static void introsort(AvArray *a, AvTracer *t) {
  int n = av_array_size(a);
  int limit = 2 * floor_log2(n);  // balanced quicksort needs about log2(n) levels; twice that means it is going badly
  av_set(t, "depth limit", av_int(limit));
  sort(a, t, 0, n - 1, 0, limit);
  av_array_range(a, "subarray", 0, -1);
}

static void run(const AvJson *input, AvTracer *t) {
  AvArray *a = av_array_json(t, "a", av_get(input, "values"));
  introsort(a, t);
}

ALGOVIZ_TOPIC("sorting/introsort", run);
