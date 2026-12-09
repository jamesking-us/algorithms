// Patience sort: deal the values onto piles as in the card game, then merge the piles by their tops.
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// Put each value on the leftmost pile whose top is at least as large. Returns the number of piles.
int deal(TracedArray& a, TracedBuckets& piles, Tracer& t) {
  int n = a.size();
  int count = 0;
  std::vector<int> top_from(n, -1);  // for each pile, the position in a of the value now on top
  std::vector<int> before(n, -1);    // for each position, the top of the pile to the left when its value was dealt
  t.note("Deal: each value goes on the leftmost pile whose top is at least as large, or starts a new pile");
  for (int i = 0; i < n; ++i) {
    a.pointer("next", i);
    int value = a.get(i);
    // Every pile's top is smaller than the top of the pile to its right, so binary search finds the pile.
    int lo = 0;
    int hi = count;
    while (lo < hi) {
      int mid = (lo + hi) / 2;
      int top = piles.key(mid, piles.size(mid) - 1);
      if (top < value) {
        lo = mid + 1;
      } else {
        hi = mid;
      }
    }
    piles.put(lo, value);
    a.mark(i, "visited");
    before[i] = lo > 0 ? top_from[lo - 1] : -1;
    top_from[lo] = i;
    if (lo == count) {
      ++count;
      t.set("pile count", count);
    }
  }
  a.pointer("next", -1);
  if (count > 0) {
    // Following "the top to the left" back from the last pile spells out an increasing subsequence.
    t.note("Piles: " + std::to_string(count) +
           ", the length of the longest increasing subsequence; one is marked");
    int i = top_from[count - 1];
    while (i >= 0) {
      a.mark(i, "path");
      i = before[i];
    }
  }
  return count;
}

// Write the values back smallest first. Every pile is sorted with its smallest value on top.
void merge(TracedArray& a, TracedBuckets& piles, int count, Tracer& t) {
  if (count == 0) {
    return;
  }
  t.note("Merge: the smallest value left is on top of some pile; a priority queue of the tops finds it");
  TracedPriorityQueue tops = t.priority_queue("pile tops");  // entries are piles, ordered by their tops
  for (int p = 0; p < count; ++p) {
    int top = piles.key(p, piles.size(p) - 1);
    tops.push(p, top);
  }
  for (int k = 0; k < a.size(); ++k) {
    int p = tops.pop();
    int size = piles.size(p);
    int value = piles.peek_key(p, size - 1);
    piles.remove(p, size - 1);
    a.set(k, value);
    a.mark(k, "done");
    if (size > 1) {
      int top = piles.key(p, size - 2);
      tops.push(p, top);
    }
  }
}

void patience_sort(TracedArray& a, Tracer& t) {
  int n = a.size();
  TracedBuckets piles = t.buckets("piles", n);  // never more piles than values; the top of a pile is its last entry
  int count = deal(a, piles, t);
  merge(a, piles, count, t);
}

void run(const Json& input, Tracer& t) {
  TracedArray a = t.array("a", input["values"]);
  patience_sort(a, t);
}

ALGOVIZ_TOPIC("sorting/patience-sort", run)

}  // namespace
