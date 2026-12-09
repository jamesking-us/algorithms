// Maximum subarray by divide and conquer: the best run lies in the left half, the right half, or across the middle.
#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// A run a[start..end] and its sum.
struct Run {
  int start;
  int end;
  int sum;
};

// The best run that contains both a[mid] and a[mid + 1]: the best end leftwards plus the best end rightwards.
Run best_crossing(TracedArray& a, int lo, int mid, int hi) {
  a.pointer("mid", mid);
  int total = 0;
  int left_sum = 0;
  int start = mid;
  for (int i = mid; i >= lo; i--) {
    total += a.get(i);
    if (i == mid || total > left_sum) {  // the run must hold a[mid], so its first sum always counts
      left_sum = total;
      start = i;
      a.range("crossing", start, mid);
    }
  }
  total = 0;
  int right_sum = 0;
  int end = mid + 1;
  for (int j = mid + 1; j <= hi; j++) {
    total += a.get(j);
    if (j == mid + 1 || total > right_sum) {
      right_sum = total;
      end = j;
      a.range("crossing", start, end);
    }
  }
  a.pointer("mid", -1);
  return {start, end, left_sum + right_sum};
}

// The run with the largest sum inside a[lo..hi].
Run best_in(TracedArray& a, Tracer& t, int lo, int hi) {
  t.enter("best", {{"lo", lo}, {"hi", hi}});
  a.range("subarray", lo, hi);
  if (lo == hi) {
    const Run answer{lo, lo, a.get(lo)};  // one value: the only run there is
    t.exit();
    return answer;
  }
  const int mid = (lo + hi) / 2;
  const Run left = best_in(a, t, lo, mid);
  const Run right = best_in(a, t, mid + 1, hi);
  a.range("subarray", lo, hi);
  const Run crossing = best_crossing(a, lo, mid, hi);
  t.set("left best", left.sum);
  t.set("crossing best", crossing.sum);
  t.set("right best", right.sum);
  Run answer = left;  // on a tie, left beats crossing and crossing beats right
  if (crossing.sum > answer.sum) answer = crossing;
  if (right.sum > answer.sum) answer = right;
  a.range("crossing", 0, -1);
  t.exit();
  return answer;
}

// Return the run of a with the largest sum of any non-empty run.
Run max_subarray(TracedArray& a, Tracer& t) {
  const Run best = best_in(a, t, 0, a.size() - 1);
  a.range("subarray", 0, -1);
  a.range("crossing", 0, -1);
  a.range("best", best.start, best.end);
  for (int i = best.start; i <= best.end; i++) {
    a.mark(i, "path");
  }
  t.set("best sum", best.sum);
  return best;
}

void run(const Json& input, Tracer& t) {
  TracedArray a = t.array("values", input["values"]);
  max_subarray(a, t);
}

ALGOVIZ_TOPIC("recursion/maximum-subarray-divide-and-conquer", run)

}  // namespace
