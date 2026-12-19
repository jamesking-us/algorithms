// Library sort (gapped insertion sort): keep gaps between the shelved values, so an insertion rarely has to shift far.
#include "algoviz/topic.h"

// Spread the `count` shelved values over the first 2 * count slots: value r goes to slot 2r + 1.
// No value ever sits to the right of its new slot, so moving them from the right end leftwards never
// overwrites a value that has not moved yet. Returns the new end of the used part.
static int rebalance(AvGrid *shelf, AvTracer *t, bool *full, int size, int count) {
  av_notef(t, "Shelved so far: %d. Spread the shelf out, with a gap before each value", count);
  AvInts slots = {0};
  for (int s = 0; s < size; s++) {
    if (full[s]) {
      av_push(&slots, s);
    }
  }
  for (int r = count - 1; r >= 0; r--) {
    int old_slot = slots.items[r];
    int new_slot = 2 * r + 1;
    if (old_slot != new_slot) {
      int value = av_grid_get(shelf, 0, old_slot);
      av_grid_clear(shelf, 0, old_slot);
      full[old_slot] = false;
      av_grid_set(shelf, 0, new_slot, value);
      full[new_slot] = true;
    }
  }
  return 2 * count;
}

// Binary search the gapped shelf[0..end-1] for the slot that x goes in, after any equal values.
// Every value left of `lo` is at most x and every value from `hi` on is larger. A probe that lands in a
// gap walks right to the nearest value; if there is none before `hi`, the gaps can all be skipped.
static int search(AvGrid *shelf, AvTracer *t, const bool *full, int end, int x) {
  int lo = 0;
  int hi = end;
  while (lo < hi) {
    av_set(t, "search", av_str(av_format("slots %d to %d", lo, hi - 1)));
    int mid = lo + (hi - lo) / 2;
    int probe = mid;
    while (probe < hi && !full[probe]) {
      av_grid_get(shelf, 0, probe);  // an empty slot: look one further right
      probe++;
    }
    if (probe == hi) {
      hi = mid;  // only gaps from mid to hi
    } else if (av_grid_get(shelf, 0, probe) <= x) {
      lo = probe + 1;
    } else {
      hi = mid;
    }
  }
  av_set(t, "search", av_null());
  return lo;
}

// Put x into the gap at `slot`, or just before it; if both are taken, shift the run that starts at
// `slot` one place right, into the first gap after it. Returns the number of values shifted.
static int place(AvGrid *shelf, bool *full, int slot, int x) {
  if (!full[slot]) {
    av_grid_set(shelf, 0, slot, x);
    full[slot] = true;
    return 0;
  }
  if (slot > 0 && !full[slot - 1]) {
    av_grid_set(shelf, 0, slot - 1, x);
    full[slot - 1] = true;
    return 0;
  }
  int gap = slot;
  while (full[gap]) {
    gap++;
  }
  for (int s = gap; s > slot; s--) {
    int moved = av_grid_get(shelf, 0, s - 1);
    av_grid_set(shelf, 0, s, moved);
  }
  full[gap] = true;
  av_grid_set(shelf, 0, slot, x);
  return gap - slot;
}

// Sort a, using a one-row shelf of 2n slots. After 1, 2, 4, 8, ... insertions the shelved values are
// spread out again with a gap before each, so that later insertions find room nearby.
static void library_sort(AvArray *a, AvGrid *shelf, AvTracer *t) {
  int n = av_array_size(a);
  int cols = av_grid_cols(shelf);
  bool *full = AV_NEW(bool, cols);  // which slots of the shelf hold a value
  int end = 0;     // slots from `end` on are all empty
  int shifts = 0;  // values moved one slot right to make room
  for (int i = 0; i < n; i++) {
    if (i > 0 && (i & (i - 1)) == 0) {
      end = rebalance(shelf, t, full, cols, i);
    }
    av_array_pointer(a, "next", i);
    int x = av_array_get(a, i);
    av_set(t, "inserting", av_int(x));
    int slot = search(shelf, t, full, end, x);
    int moved = place(shelf, full, slot, x);
    if (moved > 0) {
      shifts += moved;
      av_set(t, "shifts", av_int(shifts));
    }
    end = end > slot + 1 ? end : slot + 1;
    while (end < cols && full[end]) {
      end++;
    }
    av_array_mark(a, i, "visited");
  }
  av_array_pointer(a, "next", -1);
  av_set(t, "inserting", av_null());
  // Take the values off the shelf in order, skipping the gaps.
  av_note(t, "Take the values off the shelf from left to right, skipping the gaps");
  int k = 0;
  for (int s = 0; s < cols; s++) {
    if (full[s]) {
      int value = av_grid_get(shelf, 0, s);
      av_array_set(a, k, value);
      av_array_mark(a, k, "done");
      k++;
    }
  }
}

static void run(const AvJson *input, AvTracer *t) {
  AvArray *a = av_array_json(t, "a", av_get(input, "values"));
  int count = 2 * av_array_size(a);
  const char **slots = AV_NEW(const char *, count);
  for (int s = 0; s < count; s++) {
    slots[s] = av_format("%d", s);
  }
  AvGrid *shelf = av_table(t, "shelf", ((const char *[]){"shelf"}), 1, slots, count);
  library_sort(a, shelf, t);
}

ALGOVIZ_TOPIC("sorting/library-sort", run);
