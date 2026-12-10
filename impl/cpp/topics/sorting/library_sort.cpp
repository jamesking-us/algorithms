// Library sort (gapped insertion sort): keep gaps between the shelved values, so an insertion rarely has to shift far.
#include <algorithm>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// Spread the `count` shelved values over the first 2 * count slots: value r goes to slot 2r + 1.
// No value ever sits to the right of its new slot, so moving them from the right end leftwards never
// overwrites a value that has not moved yet. Returns the new end of the used part.
int rebalance(TracedGrid& shelf, Tracer& t, std::vector<bool>& full, int count) {
  t.note("Shelved so far: " + std::to_string(count) + ". Spread the shelf out, with a gap before each value");
  std::vector<int> slots;
  for (int s = 0; s < static_cast<int>(full.size()); ++s) {
    if (full[s]) {
      slots.push_back(s);
    }
  }
  for (int r = count - 1; r >= 0; --r) {
    int old_slot = slots[r];
    int new_slot = 2 * r + 1;
    if (old_slot != new_slot) {
      int value = shelf.get(0, old_slot);
      shelf.clear(0, old_slot);
      full[old_slot] = false;
      shelf.set(0, new_slot, value);
      full[new_slot] = true;
    }
  }
  return 2 * count;
}

// Binary search the gapped shelf[0..end-1] for the slot that x goes in, after any equal values.
// Every value left of `lo` is at most x and every value from `hi` on is larger. A probe that lands in a
// gap walks right to the nearest value; if there is none before `hi`, the gaps can all be skipped.
int search(TracedGrid& shelf, Tracer& t, const std::vector<bool>& full, int end, int x) {
  int lo = 0;
  int hi = end;
  while (lo < hi) {
    t.set("search", "slots " + std::to_string(lo) + " to " + std::to_string(hi - 1));
    int mid = lo + (hi - lo) / 2;
    int probe = mid;
    while (probe < hi && !full[probe]) {
      shelf.get(0, probe);  // an empty slot: look one further right
      ++probe;
    }
    if (probe == hi) {
      hi = mid;  // only gaps from mid to hi
    } else if (shelf.get(0, probe) <= x) {
      lo = probe + 1;
    } else {
      hi = mid;
    }
  }
  t.set("search", nullptr);
  return lo;
}

// Put x into the gap at `slot`, or just before it; if both are taken, shift the run that starts at
// `slot` one place right, into the first gap after it. Returns the number of values shifted.
int place(TracedGrid& shelf, std::vector<bool>& full, int slot, int x) {
  if (!full[slot]) {
    shelf.set(0, slot, x);
    full[slot] = true;
    return 0;
  }
  if (slot > 0 && !full[slot - 1]) {
    shelf.set(0, slot - 1, x);
    full[slot - 1] = true;
    return 0;
  }
  int gap = slot;
  while (full[gap]) {
    ++gap;
  }
  for (int s = gap; s > slot; --s) {
    int moved = shelf.get(0, s - 1);
    shelf.set(0, s, moved);
  }
  full[gap] = true;
  shelf.set(0, slot, x);
  return gap - slot;
}

// Sort a, using a one-row shelf of 2n slots. After 1, 2, 4, 8, ... insertions the shelved values are
// spread out again with a gap before each, so that later insertions find room nearby.
void library_sort(TracedArray& a, TracedGrid& shelf, Tracer& t) {
  int n = a.size();
  std::vector<bool> full(shelf.cols(), false);  // which slots of the shelf hold a value
  int end = 0;  // slots from `end` on are all empty
  int shifts = 0;  // values moved one slot right to make room
  for (int i = 0; i < n; ++i) {
    if (i > 0 && (i & (i - 1)) == 0) {
      end = rebalance(shelf, t, full, i);
    }
    a.pointer("next", i);
    int x = a.get(i);
    t.set("inserting", x);
    int slot = search(shelf, t, full, end, x);
    int moved = place(shelf, full, slot, x);
    if (moved > 0) {
      shifts += moved;
      t.set("shifts", shifts);
    }
    end = std::max(end, slot + 1);
    while (end < shelf.cols() && full[end]) {
      ++end;
    }
    a.mark(i, "visited");
  }
  a.pointer("next", -1);
  t.set("inserting", nullptr);
  // Take the values off the shelf in order, skipping the gaps.
  t.note("Take the values off the shelf from left to right, skipping the gaps");
  int k = 0;
  for (int s = 0; s < shelf.cols(); ++s) {
    if (full[s]) {
      int value = shelf.get(0, s);
      a.set(k, value);
      a.mark(k, "done");
      ++k;
    }
  }
}

void run(const Json& input, Tracer& t) {
  TracedArray a = t.array("a", input["values"]);
  std::vector<std::string> slots;
  for (int s = 0; s < 2 * a.size(); ++s) {
    slots.push_back(std::to_string(s));
  }
  TracedGrid shelf = t.table("shelf", {"shelf"}, slots);
  library_sort(a, shelf, t);
}

ALGOVIZ_TOPIC("sorting/library-sort", run)

}  // namespace
