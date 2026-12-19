// Flashsort: guess each value's class from where it lies between the minimum and maximum, move every value
// into its class's block by following cycles, then finish with insertion sort.
#include "algoviz/topic.h"

// Linear interpolation: the minimum is in class 0, the maximum in class m - 1.
static int klass(int m, int low, int high, int value) {
  return (int)((long long)(m - 1) * (value - low) / (high - low));
}

// Sort a into rising order with m = classes.cols() classes. Row 0 of `classes` counts the values in
// each class; row 1 then holds the end of each class's block, which moves down as the block fills.
static void flashsort(AvArray *a, AvGrid *classes, AvTracer *t) {
  int n = av_array_size(a);
  int m = av_grid_cols(classes);
  if (n < 2) {
    return;
  }
  // 1. Find the smallest and the largest value.
  int lo_at = 0;
  int hi_at = 0;
  av_array_pointer(a, "min", 0);
  av_array_pointer(a, "max", 0);
  for (int i = 1; i < n; i++) {
    if (av_array_less(a, i, lo_at)) {
      lo_at = i;
      av_array_pointer(a, "min", i);
    }
    if (av_array_less(a, hi_at, i)) {
      hi_at = i;
      av_array_pointer(a, "max", i);
    }
  }
  int low = av_array_get(a, lo_at);
  int high = av_array_get(a, hi_at);
  av_array_pointer(a, "min", -1);
  av_array_pointer(a, "max", -1);
  if (low == high) {
    av_note(t, "Every value is the same: nothing to do");
    return;
  }

  // 2. Count the values in each class.
  av_notef(t, "Class of v = %d * (v - %d) / (%d - %d), rounded down", m - 1, low, high, low);
  for (int k = 0; k < m; k++) {
    av_grid_set(classes, 0, k, 0);
  }
  for (int i = 0; i < n; i++) {
    int value = av_array_get(a, i);
    int k = klass(m, low, high, value);
    int count = av_grid_get(classes, 0, k);
    av_grid_set(classes, 0, k, count + 1);
  }
  // 3. Prefix sums: the block for class k ends just before position end[k].
  av_note(t, "Add up the counts: each class's block ends where the next one begins");
  int total = 0;
  for (int k = 0; k < m; k++) {
    int count = av_grid_get(classes, 0, k);
    total += count;
    av_grid_set(classes, 1, k, total);
  }
  // 4. Permute in cycles. Take a value, drop it at the top of its class's block, pick up what was there,
  //    and carry on until the cycle comes back to where it started.
  av_note(t, "Move each value into its class's block, carrying the value it displaces onwards");
  av_array_swap(a, 0, hi_at);  // the maximum goes first, so the first cycle starts from a value of class m - 1
  int moves = 0;
  int start = 0;
  int k = m - 1;
  while (moves < n - 1) {
    // A position at or past the end of its value's block has been filled already: move on to one that is not.
    while (start > av_grid_value(classes, 1, k) - 1) {
      start++;
      k = klass(m, low, high, av_array_get(a, start));
    }
    av_array_pointer(a, "cycle", start);
    int flash = av_array_get(a, start);
    while (start != av_grid_value(classes, 1, k)) {
      av_set(t, "carrying", av_int(flash));
      k = klass(m, low, high, flash);
      int slot = av_grid_get(classes, 1, k) - 1;
      av_grid_set(classes, 1, k, slot);
      av_array_pointer(a, "slot", slot);
      int held = av_array_get(a, slot);
      av_array_set(a, slot, flash);
      flash = held;
      moves++;
    }
    av_set(t, "carrying", av_null());  // the cycle closed: the value left in hand was the one it started from
    av_array_pointer(a, "slot", -1);
  }
  av_array_pointer(a, "cycle", -1);
  // 5. Each value is now in its class's block; insertion sort puts each block in order.
  av_note(t, "Every value is in its class's block: insertion sort finishes the job");
  for (int i = 1; i < n; i++) {
    av_array_range(a, "insertion sort", 0, i);
    int j = i;
    while (j > 0 && av_array_less(a, j, j - 1)) {
      av_array_swap(a, j - 1, j);
      j--;
    }
  }
  av_array_range(a, "insertion sort", 0, -1);
  for (int i = 0; i < n; i++) {
    av_array_mark(a, i, "done");
  }
}

static void run(const AvJson *input, AvTracer *t) {
  int m = (int)av_get_int(input, "classes");
  AvArray *a = av_array_json(t, "a", av_get(input, "values"));
  const char **cols = AV_NEW(const char *, m);
  for (int k = 0; k < m; k++) {
    cols[k] = av_format("%d", k);
  }
  AvGrid *classes = av_table(t, "classes", ((const char *[]){"count", "end"}), 2, cols, m);
  flashsort(a, classes, t);
}

ALGOVIZ_TOPIC("sorting/flashsort", run);
