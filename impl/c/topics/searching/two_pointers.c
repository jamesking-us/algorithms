// Two pointers: find two values in a sorted array that add up to a target.
#include "algoviz/topic.h"

typedef struct {
  int left;
  int right;
} Pair;

// Return indices {left, right}, left < right, with a[left] + a[right] == target.
// The array must be sorted. Returns {-1, -1} if no such pair exists.
static Pair pair_with_sum(AvArray *a, AvTracer *t, int target) {
  av_set(t, "target", av_int(target));
  int left = 0;
  int right = av_array_size(a) - 1;
  av_array_pointer(a, "left", left);
  av_array_pointer(a, "right", right);
  while (left < right) {
    long long total = av_array_get(a, left);
    total += av_array_get(a, right);
    av_set(t, "sum", av_int(total));
    if (total == target) {
      av_array_mark(a, left, "path");
      av_array_mark(a, right, "path");
      return (Pair){left, right};
    }
    if (total < target) {
      av_array_mark(a, left, "rejected");  // too small even with the largest value left
      left++;
      av_array_pointer(a, "left", left);
    } else {
      av_array_mark(a, right, "rejected");  // too large even with the smallest value left
      right--;
      av_array_pointer(a, "right", right);
    }
  }
  av_note(t, "The pointers met: no two values add up to the target");
  return (Pair){-1, -1};
}

static void run(const AvJson *input, AvTracer *t) {
  AvArray *a = av_array_json(t, "a", av_get(input, "values"));
  pair_with_sum(a, t, (int)av_get_int(input, "target"));
}

ALGOVIZ_TOPIC("searching/two-pointers", run);
