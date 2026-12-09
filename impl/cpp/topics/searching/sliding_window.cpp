// Sliding window: the largest sum of k consecutive values, in one pass.
#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// Return the largest sum of any k consecutive values. Requires 1 <= k <= a.size().
int max_window_sum(TracedArray& a, Tracer& t, int k) {
  t.set("k", k);
  a.range("window", 0, k - 1);
  int total = 0;
  for (int i = 0; i < k; ++i) {
    total += a.get(i);
  }
  t.set("sum", total);
  int best = total;
  int best_start = 0;
  t.set("best", best);
  a.pointer("best", best_start);

  for (int right = k; right < a.size(); ++right) {
    int left = right - k + 1;
    total += a.get(right);  // this value enters the window
    total -= a.get(left - 1);  // this value leaves it
    a.range("window", left, right);
    t.set("sum", total);
    if (total > best) {
      best = total;
      best_start = left;
      t.set("best", best);
      a.pointer("best", best_start);
    }
  }

  a.range("window", best_start, best_start + k - 1);
  for (int i = best_start; i < best_start + k; ++i) {
    a.mark(i, "path");
  }
  return best;
}

void run(const Json& input, Tracer& t) {
  TracedArray a = t.array("a", input["values"]);
  max_window_sum(a, t, static_cast<int>(input["k"].as_int()));
}

ALGOVIZ_TOPIC("searching/sliding-window", run)

}  // namespace
