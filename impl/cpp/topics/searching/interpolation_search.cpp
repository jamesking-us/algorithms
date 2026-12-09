// Interpolation search: guess where the target is from the values at the two ends.
#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// Return an index of target in the sorted array a, or -1 if it is absent.
int interpolation_search(TracedArray& a, Tracer& t, int target) {
  t.set("target", target);
  int lo = 0;
  int hi = a.size() - 1;
  a.range("search", lo, hi);
  a.pointer("lo", lo);
  a.pointer("hi", hi);
  while (lo <= hi) {
    int low = a.get(lo);
    int high = a.get(hi);
    if (target < low || target > high) {
      break;
    }
    int probe;
    if (low == high) {
      probe = lo;  // every value left equals the target; also avoids dividing by zero
    } else {
      // The product can exceed the range of int, so it is computed in 64 bits.
      probe = lo + static_cast<int>(static_cast<long long>(target - low) * (hi - lo) / (high - low));
    }
    a.pointer("probe", probe);
    int value = a.get(probe);
    if (value == target) {
      a.mark(probe, "path");
      return probe;
    }
    if (value < target) {
      lo = probe + 1;
      a.pointer("lo", lo);
    } else {
      hi = probe - 1;
      a.pointer("hi", hi);
    }
    a.range("search", lo, hi);
  }
  a.pointer("probe", -1);
  t.note("The target is outside the values that remain: it is not in the array");
  return -1;
}

void run(const Json& input, Tracer& t) {
  TracedArray a = t.array("a", input["values"]);
  interpolation_search(a, t, static_cast<int>(input["target"].as_int()));
}

ALGOVIZ_TOPIC("searching/interpolation-search", run)

}  // namespace
