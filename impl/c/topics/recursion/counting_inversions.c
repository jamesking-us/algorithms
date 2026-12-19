// Counting inversions: merge sort that also counts the pairs it finds out of order.
#include "algoviz/topic.h"

// Sorts an array by merge sort, adding up the inversions each merge uncovers.
typedef struct {
  AvArray *a;
  AvArray *aux;  // scratch space: each merge overwrites the part it uses
  AvTracer *t;
  int64_t total;  // inversions found so far
} InversionCounter;

// Merge the sorted runs a[lo..mid] and a[mid+1..hi], counting the pairs split between them that are out of order.
static void merge(InversionCounter *s, int lo, int mid, int hi) {
  AvArray *a = s->a;
  AvArray *aux = s->aux;
  av_array_range(a, "subarray", lo, hi);
  av_array_range(aux, "left run", lo, mid);
  av_array_range(aux, "right run", mid + 1, hi);
  for (int k = lo; k <= hi; k++) {
    av_array_set(aux, k, av_array_get(a, k));
  }
  int i = lo;
  int j = mid + 1;
  const int64_t before = s->total;
  for (int k = lo; k <= hi; k++) {
    if (i > mid || (j <= hi && av_array_less(aux, j, i))) {
      if (i <= mid) {
        // The right value is smaller than every value still waiting in the left run.
        // It stood behind each of them, so each one makes an inversion with it.
        av_array_range(aux, "greater and before it", i, mid);
        s->total += mid - i + 1;
        av_set(s->t, "inversions", av_int(s->total));
      }
      av_array_set(a, k, av_array_get(aux, j));
      j++;
    } else {
      av_array_set(a, k, av_array_get(aux, i));
      i++;
    }
  }
  if (s->total > before) {
    av_array_range(aux, "greater and before it", 0, -1);
  }
}

// Sort a[lo..hi], counting the inversions inside it.
static void sort_range(InversionCounter *s, int lo, int hi) {
  av_enter_with(s->t, "sort", {"lo", av_int(lo)}, {"hi", av_int(hi)});
  if (lo < hi) {
    const int mid = (lo + hi) / 2;
    sort_range(s, lo, mid);
    sort_range(s, mid + 1, hi);
    merge(s, lo, mid, hi);
  }
  av_exit(s->t);
}

// Sort a and return the number of pairs i < j with a[i] > a[j] it had before.
static int64_t count_inversions(AvArray *a, AvTracer *t) {
  InversionCounter counter = {a, av_array(t, "aux", av_array_values(a), av_array_size(a)), t, 0};
  av_set(t, "inversions", av_int(0));
  sort_range(&counter, 0, av_array_size(a) - 1);
  av_array_range(a, "subarray", 0, -1);
  av_array_range(counter.aux, "left run", 0, -1);
  av_array_range(counter.aux, "right run", 0, -1);
  return counter.total;
}

static void run(const AvJson *input, AvTracer *t) {
  AvArray *a = av_array_json(t, "values", av_get(input, "values"));
  count_inversions(a, t);
}

ALGOVIZ_TOPIC("recursion/counting-inversions", run);
