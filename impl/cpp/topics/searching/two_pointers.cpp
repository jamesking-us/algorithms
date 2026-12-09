// Two pointers: find two values in a sorted array that add up to a target.
#include <utility>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// Return indices {left, right}, left < right, with a[left] + a[right] == target.
// The array must be sorted. Returns {-1, -1} if no such pair exists.
std::pair<int, int> pair_with_sum(TracedArray& a, Tracer& t, int target) {
  t.set("target", target);
  int left = 0;
  int right = a.size() - 1;
  a.pointer("left", left);
  a.pointer("right", right);
  while (left < right) {
    int total = a.get(left);
    total += a.get(right);
    t.set("sum", total);
    if (total == target) {
      a.mark(left, "path");
      a.mark(right, "path");
      return {left, right};
    }
    if (total < target) {
      a.mark(left, "rejected");  // too small even with the largest value left
      ++left;
      a.pointer("left", left);
    } else {
      a.mark(right, "rejected");  // too large even with the smallest value left
      --right;
      a.pointer("right", right);
    }
  }
  t.note("The pointers met: no two values add up to the target");
  return {-1, -1};
}

void run(const Json& input, Tracer& t) {
  TracedArray a = t.array("a", input["values"]);
  pair_with_sum(a, t, static_cast<int>(input["target"].as_int()));
}

ALGOVIZ_TOPIC("searching/two-pointers", run)

}  // namespace
