// Cycle sort: write every value straight into its final place, following the cycles of the permutation.
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// The final position of `value`: `start` plus the number of smaller values after `start`.
int find_place(TracedArray& a, int start, int value) {
  int place = start;
  for (int i = start + 1; i < a.size(); ++i) {
    if (a.get(i) < value) {
      ++place;
    }
  }
  a.pointer("place", place);
  return place;
}

void cycle_sort(TracedArray& a, Tracer& t) {
  int n = a.size();
  TracedArray item = t.array("item", std::vector<int>{0});  // the value in hand, on its way to its place
  item.extent(0, 1);                                        // empty for now
  int writes = 0;                                           // writes into a
  t.set("writes", writes);
  for (int start = 0; start < n - 1; ++start) {
    int value = a.get(start);
    int place = find_place(a, start, value);
    if (place == start) {
      a.mark(start, "done");  // already where it belongs
      continue;
    }
    item.set(0, value);
    a.mark(start, "active");  // its slot is free until the cycle comes back round to it
    while (true) {
      int displaced = a.get(place);
      while (displaced == value) {  // a copy is already there: step past it, so each copy gets a slot
        ++place;
        a.pointer("place", place);
        displaced = a.get(place);
      }
      a.set(place, value);
      a.mark(place, "done");
      ++writes;
      t.set("writes", writes);
      if (place == start) {
        item.extent(0, 1);  // the cycle is closed: nothing left in hand
        break;
      }
      value = displaced;
      item.set(0, value);
      place = find_place(a, start, value);
    }
  }
  a.pointer("place", -1);
  if (n > 0) {
    a.mark(n - 1, "done");  // the one value left is the largest
  }
}

void run(const Json& input, Tracer& t) {
  TracedArray a = t.array("a", input["values"]);
  cycle_sort(a, t);
}

ALGOVIZ_TOPIC("sorting/cycle-sort", run)

}  // namespace
