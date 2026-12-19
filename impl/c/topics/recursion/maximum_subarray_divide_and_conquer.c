// Maximum subarray by divide and conquer: the best run lies in the left half, the right half, or across the middle.
#include "algoviz/topic.h"

// A run a[start..end] and its sum.
typedef struct {
  int start;
  int end;
  int sum;
} Run;

// The best run that contains both a[mid] and a[mid + 1]: the best end leftwards plus the best end rightwards.
static Run best_crossing(AvArray *a, int lo, int mid, int hi) {
  av_array_pointer(a, "mid", mid);
  int total = 0;
  int left_sum = 0;
  int start = mid;
  for (int i = mid; i >= lo; i--) {
    total += av_array_get(a, i);
    if (i == mid || total > left_sum) {  // the run must hold a[mid], so its first sum always counts
      left_sum = total;
      start = i;
      av_array_range(a, "crossing", start, mid);
    }
  }
  total = 0;
  int right_sum = 0;
  int end = mid + 1;
  for (int j = mid + 1; j <= hi; j++) {
    total += av_array_get(a, j);
    if (j == mid + 1 || total > right_sum) {
      right_sum = total;
      end = j;
      av_array_range(a, "crossing", start, end);
    }
  }
  av_array_pointer(a, "mid", -1);
  return (Run){start, end, left_sum + right_sum};
}

// The run with the largest sum inside a[lo..hi].
static Run best_in(AvArray *a, AvTracer *t, int lo, int hi) {
  av_enter_with(t, "best", {"lo", av_int(lo)}, {"hi", av_int(hi)});
  av_array_range(a, "subarray", lo, hi);
  if (lo == hi) {
    const Run answer = {lo, lo, av_array_get(a, lo)};  // one value: the only run there is
    av_exit(t);
    return answer;
  }
  const int mid = (lo + hi) / 2;
  const Run left = best_in(a, t, lo, mid);
  const Run right = best_in(a, t, mid + 1, hi);
  av_array_range(a, "subarray", lo, hi);
  const Run crossing = best_crossing(a, lo, mid, hi);
  av_set(t, "left best", av_int(left.sum));
  av_set(t, "crossing best", av_int(crossing.sum));
  av_set(t, "right best", av_int(right.sum));
  Run answer = left;  // on a tie, left beats crossing and crossing beats right
  if (crossing.sum > answer.sum) answer = crossing;
  if (right.sum > answer.sum) answer = right;
  av_array_range(a, "crossing", 0, -1);
  av_exit(t);
  return answer;
}

// Return the run of a with the largest sum of any non-empty run.
static Run max_subarray(AvArray *a, AvTracer *t) {
  const Run best = best_in(a, t, 0, av_array_size(a) - 1);
  av_array_range(a, "subarray", 0, -1);
  av_array_range(a, "crossing", 0, -1);
  av_array_range(a, "best", best.start, best.end);
  for (int i = best.start; i <= best.end; i++) {
    av_array_mark(a, i, "path");
  }
  av_set(t, "best sum", av_int(best.sum));
  return best;
}

static void run(const AvJson *input, AvTracer *t) {
  AvArray *a = av_array_json(t, "values", av_get(input, "values"));
  max_subarray(a, t);
}

ALGOVIZ_TOPIC("recursion/maximum-subarray-divide-and-conquer", run);
