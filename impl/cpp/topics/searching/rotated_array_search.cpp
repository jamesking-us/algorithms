// Search in a rotated sorted array: binary search, deciding at each step which half is still in sorted order.
#include <string>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

std::string str(int value) { return std::to_string(value); }

// Return the index of target in a, or -1 if it is absent.
// a is a rising array of distinct values that has been rotated: some prefix was moved to the end.
int rotated_search(TracedArray& a, Tracer& t, int target) {
  t.set("target", target);
  int lo = 0;
  int hi = a.size() - 1;
  a.range("search", lo, hi);
  while (lo <= hi) {
    int old_lo = lo;
    int old_hi = hi;
    int mid = lo + (hi - lo) / 2;
    a.pointer("mid", mid);
    int value = a.get(mid);
    if (value == target) {
      a.mark(mid, "path");
      a.range("sorted half", 0, -1);
      return mid;
    }
    int first = a.get(lo);
    if (first <= value) {
      // a[lo..mid] rises: the break, if any, is to the right of mid.
      a.range("sorted half", lo, mid);
      if (first <= target && target < value) {
        t.note("a[" + str(lo) + ".." + str(mid) + "] is sorted and " + str(first) + " <= " + str(target) + " < " + str(value) +
               ": keep the left half");
        hi = mid - 1;
      } else {
        t.note("a[" + str(lo) + ".." + str(mid) + "] is sorted but " + str(target) + " is not between " + str(first) + " and " +
               str(value) + ": keep the right half");
        lo = mid + 1;
      }
    } else {
      // The break is in a[lo..mid], so a[mid..hi] rises.
      int last = a.get(hi);
      a.range("sorted half", mid, hi);
      if (value < target && target <= last) {
        t.note("a[" + str(mid) + ".." + str(hi) + "] is sorted and " + str(value) + " < " + str(target) + " <= " + str(last) +
               ": keep the right half");
        lo = mid + 1;
      } else {
        t.note("a[" + str(mid) + ".." + str(hi) + "] is sorted but " + str(target) + " is not between " + str(value) + " and " +
               str(last) + ": keep the left half");
        hi = mid - 1;
      }
    }
    for (int i = old_lo; i <= old_hi; ++i) {
      if (i < lo || i > hi) {
        a.mark(i, "rejected");
      }
    }
    a.range("search", lo, hi);
  }
  a.pointer("mid", -1);
  a.range("sorted half", 0, -1);
  t.note("The search range is empty: the target is not in the array");
  return -1;
}

void run(const Json& input, Tracer& t) {
  TracedArray a = t.array("a", input["values"]);
  rotated_search(a, t, static_cast<int>(input["target"].as_int()));
}

ALGOVIZ_TOPIC("searching/rotated-array-search", run)

}  // namespace
