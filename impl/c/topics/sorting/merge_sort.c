// Top-down merge sort with one auxiliary array.
#include "algoviz/topic.h"

// Merge the sorted runs a[lo..mid] and a[mid+1..hi] into one sorted run.
static void merge(AvArray *a, AvArray *aux, int lo, int mid, int hi) {
  bool last = lo == 0 && hi == av_array_size(a) - 1;  // the last merge puts every value in its final position
  av_array_range(a, "subarray", lo, hi);
  av_array_range(aux, "left run", lo, mid);
  av_array_range(aux, "right run", mid + 1, hi);
  for (int k = lo; k <= hi; k++) {
    int v = av_array_get(a, k);
    av_array_set(aux, k, v);
  }
  int i = lo;
  int j = mid + 1;
  for (int k = lo; k <= hi; k++) {
    // Take from the right run only if its value is strictly smaller, so equal values keep their order.
    if (i > mid || (j <= hi && av_array_less(aux, j, i))) {
      int v = av_array_get(aux, j);
      av_array_set(a, k, v);
      j++;
    } else {
      int v = av_array_get(aux, i);
      av_array_set(a, k, v);
      i++;
    }
    if (last) {
      av_array_mark(a, k, "done");
    }
  }
}

static void sort(AvArray *a, AvArray *aux, AvTracer *t, int lo, int hi) {
  av_enter_with(t, "sort", {"lo", av_int(lo)}, {"hi", av_int(hi)});
  if (lo < hi) {
    int mid = lo + (hi - lo) / 2;
    sort(a, aux, t, lo, mid);
    sort(a, aux, t, mid + 1, hi);
    merge(a, aux, lo, mid, hi);
  }
  av_exit(t);
}

static void merge_sort(AvArray *a, AvTracer *t) {
  // scratch space: each merge overwrites the part it uses
  AvArray *aux = av_array(t, "aux", av_array_values(a), av_array_size(a));
  sort(a, aux, t, 0, av_array_size(a) - 1);
  av_array_range(a, "subarray", 0, -1);
  av_array_range(aux, "left run", 0, -1);
  av_array_range(aux, "right run", 0, -1);
  if (av_array_size(a) == 1) {
    av_array_mark(a, 0, "done");
  }
}

static void run(const AvJson *input, AvTracer *t) {
  AvArray *a = av_array_json(t, "a", av_get(input, "values"));
  merge_sort(a, t);
}

ALGOVIZ_TOPIC("sorting/merge-sort", run);
