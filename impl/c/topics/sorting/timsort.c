// Timsort: find the runs that are already in order, then merge them, keeping the stack of runs balanced.
#include "algoviz/topic.h"

typedef struct {
  int start;
  int length;
} Run;

typedef AV_VEC(Run) Runs;

// What the run at this height of the stack is called on screen: "1st run" is the bottom one.
static const char *run_name(int depth) {
  static const char *const suffixes[] = {"st", "nd", "rd"};
  return av_format("%d%s run", depth + 1, depth < 3 ? suffixes[depth] : "th");
}

static const char *lengths(const Runs *runs) {
  const char *text = "";
  for (int k = 0; k < runs->len; k++) {
    text = k == 0 ? av_format("%d", runs->items[k].length) : av_format("%s, %d", text, runs->items[k].length);
  }
  return text;
}

// Length of the run that starts at lo. A strictly falling run is reversed, so every run ends up rising.
static int count_run(AvArray *a, AvTracer *t, int lo) {
  int n = av_array_size(a);
  int hi = lo + 1;
  if (hi == n) {
    return 1;
  }
  if (av_array_less(a, hi, lo)) {
    // Falling. It must fall strictly: reversing a run that held equal values would swap their order.
    while (hi + 1 < n && av_array_less(a, hi + 1, hi)) {
      hi++;
    }
    av_notef(t, "Positions %d to %d fall strictly: reverse them to make a rising run", lo, hi);
    for (int i = lo, j = hi; i < j; i++, j--) {
      av_array_swap(a, i, j);
    }
  } else {
    while (hi + 1 < n && !av_array_less(a, hi + 1, hi)) {
      hi++;
    }
  }
  return hi - lo + 1;
}

// Sort a[lo..hi], given that a[lo..start-1] is sorted already. (Real Timsort finds each place by binary search.)
static void insertion_sort(AvArray *a, int lo, int hi, int start) {
  for (int i = start; i <= hi; i++) {
    int j = i;
    while (j > lo && av_array_less(a, j, j - 1)) {
      av_array_swap(a, j - 1, j);
      j--;
    }
  }
}

// Merge the sorted runs a[lo..mid-1] and a[mid..hi]: copy both into the buffer and write them back in order.
static void merge(AvArray *a, AvArray *buffer, int lo, int mid, int hi) {
  int left = mid - lo;
  int count = hi - lo + 1;
  av_array_range(buffer, "left run", 0, left - 1);
  av_array_range(buffer, "right run", left, count - 1);
  for (int c = 0; c < count; c++) {
    int v = av_array_get(a, lo + c);
    av_array_set(buffer, c, v);
  }
  int i = 0;
  int j = left;
  int k = lo;
  while (i < left) {  // once the left run is used up, what remains of the right run is already in place
    // Take from the right run only if its value is strictly smaller, so equal values keep their order.
    if (j < count && av_array_less(buffer, j, i)) {
      int v = av_array_get(buffer, j);
      av_array_set(a, k, v);
      j++;
    } else {
      int v = av_array_get(buffer, i);
      av_array_set(a, k, v);
      i++;
    }
    k++;
  }
  av_array_range(buffer, "left run", 0, -1);
  av_array_range(buffer, "right run", 0, -1);
  av_array_extent(buffer, 0, av_array_size(buffer));
}

// Merge runs[k] with runs[k + 1], the run that follows it in the array, and close the gap in the stack.
static void merge_at(AvArray *a, AvArray *buffer, AvTracer *t, Runs *runs, int k) {
  Run left = runs->items[k];
  Run right = runs->items[k + 1];
  merge(a, buffer, left.start, right.start, right.start + right.length - 1);
  runs->items[k] = (Run){left.start, left.length + right.length};
  av_remove(runs, k + 1);
  int depth = runs->len;
  av_array_range(a, run_name(depth), 0, -1);
  for (int i = k; i < depth; i++) {
    av_array_range(a, run_name(i), runs->items[i].start, runs->items[i].start + runs->items[i].length - 1);
  }
  av_set(t, "run lengths", av_str(lengths(runs)));
}

// Merge until, reading down the stack, each run is longer than the one above it
// and longer than the two above it together.
static void merge_collapse(AvArray *a, AvArray *buffer, AvTracer *t, Runs *runs) {
  while (runs->len > 1) {
    int k = runs->len - 2;  // runs[k] and runs[k + 1] are the top two
    int x = runs->items[k].length;
    int y = runs->items[k + 1].length;
    const char *reason;
    if (k > 0 && runs->items[k - 1].length <= x + y) {
      int w = runs->items[k - 1].length;
      reason = av_format("Lengths %d, %d, %d: %d is not more than %d + %d", w, x, y, w, x, y);
      if (w < y) {
        k--;  // merge the middle run into the shorter of its neighbours
      }
    } else if (k > 1 && runs->items[k - 2].length <= runs->items[k - 1].length + x) {
      int v = runs->items[k - 2].length;
      int w = runs->items[k - 1].length;
      reason = av_format("Lengths %d, %d, %d: %d is not more than %d + %d", v, w, x, v, w, x);
      if (w < y) {
        k--;
      }
    } else if (x <= y) {
      reason = av_format("Lengths %d, %d: %d is not more than %d", x, y, x, y);
    } else {
      break;
    }
    av_notef(t, "%s. Merge the %s with the %s", reason, run_name(k), run_name(k + 1));
    merge_at(a, buffer, t, runs, k);
  }
}

// Sort a. Stable: equal values keep their order. Runs shorter than min_run are extended to it.
// CPython and Java choose min_run between 32 and 64 from the length of the array.
static void timsort(AvArray *a, AvTracer *t, int min_run) {
  int n = av_array_size(a);
  // Scratch space for merging, empty between merges.
  AvArray *buffer = av_array(t, "buffer", AV_NEW(int, n), n);
  av_array_extent(buffer, 0, n);
  Runs runs = {0};  // the stack: runs[0] is at the bottom and starts at index 0, each run starts where the one below ends
  int lo = 0;
  if (n > 0) {
    av_array_range(a, "rest", 0, n - 1);  // the part of the input that is not in a run yet
  }
  while (lo < n) {
    int length = count_run(a, t, lo);
    int depth = runs.len;
    av_array_range(a, run_name(depth), lo, lo + length - 1);
    int forced = min_run < n - lo ? min_run : n - lo;
    if (length < forced) {
      av_notef(t, "Only %d in order: extend the run to %d values by insertion sort", length, forced);
      av_array_range(a, run_name(depth), lo, lo + forced - 1);
      insertion_sort(a, lo, lo + forced - 1, lo + length);
      length = forced;
    }
    av_push(&runs, (Run){lo, length});
    lo += length;
    av_array_range(a, "rest", lo, n - 1);
    av_set(t, "run lengths", av_str(lengths(&runs)));
    merge_collapse(a, buffer, t, &runs);
  }
  if (runs.len > 1) {
    av_note(t, "The input is used up: merge the runs that are left, from the top of the stack down");
  }
  while (runs.len > 1) {
    int k = runs.len - 2;
    if (k > 0 && runs.items[k - 1].length < runs.items[k + 1].length) {
      k--;
    }
    merge_at(a, buffer, t, &runs, k);
  }
  if (n > 0) {
    av_array_range(a, run_name(0), 0, -1);
  }
  for (int i = 0; i < n; i++) {
    av_array_mark(a, i, "done");
  }
}

static void run(const AvJson *input, AvTracer *t) {
  AvArray *a = av_array_json(t, "a", av_get(input, "values"));
  timsort(a, t, (int)av_get_int(input, "min_run"));
}

ALGOVIZ_TOPIC("sorting/timsort", run);
