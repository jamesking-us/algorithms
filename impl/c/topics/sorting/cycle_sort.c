// Cycle sort: write every value straight into its final place, following the cycles of the permutation.
#include "algoviz/topic.h"

// The final position of `value`: `start` plus the number of smaller values after `start`.
static int find_place(AvArray *a, int start, int value) {
  int place = start;
  for (int i = start + 1; i < av_array_size(a); i++) {
    if (av_array_get(a, i) < value) {
      place++;
    }
  }
  av_array_pointer(a, "place", place);
  return place;
}

static void cycle_sort(AvArray *a, AvTracer *t) {
  int n = av_array_size(a);
  AvArray *item = av_array(t, "item", ((int[]){0}), 1);  // the value in hand, on its way to its place
  av_array_extent(item, 0, 1);                           // empty for now
  int writes = 0;                                        // writes into a
  av_set(t, "writes", av_int(writes));
  for (int start = 0; start < n - 1; start++) {
    int value = av_array_get(a, start);
    int place = find_place(a, start, value);
    if (place == start) {
      av_array_mark(a, start, "done");  // already where it belongs
      continue;
    }
    av_array_set(item, 0, value);
    av_array_mark(a, start, "active");  // its slot is free until the cycle comes back round to it
    while (true) {
      int displaced = av_array_get(a, place);
      while (displaced == value) {  // a copy is already there: step past it, so each copy gets a slot
        place++;
        av_array_pointer(a, "place", place);
        displaced = av_array_get(a, place);
      }
      av_array_set(a, place, value);
      av_array_mark(a, place, "done");
      writes++;
      av_set(t, "writes", av_int(writes));
      if (place == start) {
        av_array_extent(item, 0, 1);  // the cycle is closed: nothing left in hand
        break;
      }
      value = displaced;
      av_array_set(item, 0, value);
      place = find_place(a, start, value);
    }
  }
  av_array_pointer(a, "place", -1);
  if (n > 0) {
    av_array_mark(a, n - 1, "done");  // the one value left is the largest
  }
}

static void run(const AvJson *input, AvTracer *t) {
  AvArray *a = av_array_json(t, "a", av_get(input, "values"));
  cycle_sort(a, t);
}

ALGOVIZ_TOPIC("sorting/cycle-sort", run);
