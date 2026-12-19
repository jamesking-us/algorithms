// Median of medians: selection in linear time in the worst case, by choosing a pivot that cannot be bad.
#include "algoviz/topic.h"

static void select_kth(AvArray *a, AvTracer *t, int lo, int hi, int k);

// Sort a[lo..hi], at most five values.
static void insertion_sort(AvArray *a, int lo, int hi) {
  for (int i = lo + 1; i <= hi; i++) {
    for (int j = i; j > lo && av_array_less(a, j, j - 1); j--) {
      av_array_swap(a, j - 1, j);
    }
  }
}

typedef struct {
  int lt;
  int gt;
} Split;

// Split a[lo..hi] three ways around the value at index pivot.
// Returns {lt, gt}: a[lo..lt-1] is smaller than the pivot, a[lt..gt] equals it, a[gt+1..hi] is larger.
static Split partition(AvArray *a, int lo, int hi, int pivot) {
  av_array_swap(a, pivot, hi);  // park the pivot at the end while the others are split
  av_array_mark(a, hi, "pivot");
  // Throughout the loop:
  //   a[lo..lt-1] < pivot,  a[lt..i-1] == pivot,  a[i..gt] not examined yet,  a[gt+1..hi-1] > pivot.
  int lt = lo;
  int i = lo;
  int gt = hi - 1;
  while (i <= gt) {
    if (av_array_less(a, i, hi)) {
      av_array_swap(a, lt, i);
      lt++;
      i++;
    } else if (av_array_less(a, hi, i)) {
      av_array_swap(a, i, gt);
      gt--;
    } else {
      i++;
    }
  }
  gt++;
  av_array_swap(a, gt, hi);  // the pivot joins the values equal to it
  av_array_mark(a, hi, "idle");
  for (int j = lt; j <= gt; j++) {
    av_array_mark(a, j, "done");
  }
  return (Split){lt, gt};
}

// Find a pivot for a[lo..hi] that is certain to be near the middle; return its index.
static int median_of_group_medians(AvArray *a, AvTracer *t, int lo, int hi) {
  // Sort each group of five (the last may be shorter): its median is then its middle value.
  for (int start = lo; start <= hi; start += 5) {
    int end = start + 4 < hi ? start + 4 : hi;
    av_array_range(a, "group", start, end);
    insertion_sort(a, start, end);
    av_array_mark(a, (start + end) / 2, "active");
  }
  av_array_range(a, "group", 0, -1);
  // Gather the medians at the front of the range.
  int count = 0;
  for (int start = lo; start <= hi; start += 5) {
    int median = (start + (start + 4 < hi ? start + 4 : hi)) / 2;
    av_array_mark(a, median, "idle");
    av_array_swap(a, lo + count, median);
    count++;
  }
  av_array_range(a, "row of medians", lo, lo + count - 1);
  // Their median is found by this same algorithm, on a fifth as many values.
  int middle = lo + (count - 1) / 2;
  select_kth(a, t, lo, lo + count - 1, middle);
  if (count > 5) {  // that call partitioned: its marks are true of the medians, not of this range
    for (int i = lo; i < lo + count; i++) {
      av_array_mark(a, i, "idle");
    }
  }
  av_array_range(a, "row of medians", 0, -1);
  return middle;
}

// Rearrange a[lo..hi] so that a[k] holds the value that sorting the range would put there.
static void select_kth(AvArray *a, AvTracer *t, int lo, int hi, int k) {
  av_enter_with(t, "select", {"lo", av_int(lo)}, {"hi", av_int(hi)}, {"k", av_int(k)});
  av_array_range(a, "search", lo, hi);
  if (hi - lo < 5) {
    insertion_sort(a, lo, hi);
  } else {
    int pivot = median_of_group_medians(a, t, lo, hi);
    av_array_range(a, "search", lo, hi);
    Split split = partition(a, lo, hi, pivot);
    int lt = split.lt;
    int gt = split.gt;
    av_notef(t, "Pivot %d: %d of the %d values are smaller and %d are larger", av_array_peek(a, lt), lt - lo,
             hi - lo + 1, hi - gt);
    if (k < lt) {
      select_kth(a, t, lo, lt - 1, k);
    } else if (k > gt) {
      select_kth(a, t, gt + 1, hi, k);
    }
  }
  av_exit(t);
}

// Return the k-th smallest value, counting from k = 0 for the minimum.
// Rearranges a so that the answer is at index k. Requires 0 <= k < a.size().
static int median_of_medians(AvArray *a, AvTracer *t, int k) {
  av_set(t, "k", av_int(k));
  av_array_pointer(a, "k", k);
  select_kth(a, t, 0, av_array_size(a) - 1, k);
  av_array_range(a, "search", k, k);
  int answer = av_array_get(a, k);
  av_array_mark(a, k, "path");
  return answer;
}

static void run(const AvJson *input, AvTracer *t) {
  AvArray *a = av_array_json(t, "a", av_get(input, "values"));
  median_of_medians(a, t, (int)av_get_int(input, "k"));
}

ALGOVIZ_TOPIC("searching/median-of-medians", run);
