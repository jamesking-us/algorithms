// Sliding window: the largest sum of k consecutive values, in one pass.
#include "algoviz/topic.h"

// Return the largest sum of any k consecutive values. Requires 1 <= k <= a.size().
static long long max_window_sum(AvArray *a, AvTracer *t, int k) {
  av_set(t, "k", av_int(k));
  av_array_range(a, "window", 0, k - 1);
  long long total = 0;
  for (int i = 0; i < k; i++) {
    total += av_array_get(a, i);
  }
  av_set(t, "sum", av_int(total));
  long long best = total;
  int best_start = 0;
  av_set(t, "best", av_int(best));
  av_array_pointer(a, "best", best_start);

  for (int right = k; right < av_array_size(a); right++) {
    int left = right - k + 1;
    total += av_array_get(a, right);     // this value enters the window
    total -= av_array_get(a, left - 1);  // this value leaves it
    av_array_range(a, "window", left, right);
    av_set(t, "sum", av_int(total));
    if (total > best) {
      best = total;
      best_start = left;
      av_set(t, "best", av_int(best));
      av_array_pointer(a, "best", best_start);
    }
  }

  av_array_range(a, "window", best_start, best_start + k - 1);
  for (int i = best_start; i < best_start + k; i++) {
    av_array_mark(a, i, "path");
  }
  return best;
}

static void run(const AvJson *input, AvTracer *t) {
  AvArray *a = av_array_json(t, "a", av_get(input, "values"));
  max_window_sum(a, t, (int)av_get_int(input, "k"));
}

ALGOVIZ_TOPIC("searching/sliding-window", run);
