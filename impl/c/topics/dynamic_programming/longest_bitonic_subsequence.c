// Longest bitonic subsequence: the longest run that rises and then falls, from two passes of LIS.
#include "algoviz/topic.h"

// Return the indices of a longest subsequence of a that strictly increases and then strictly decreases.
static AvInts longest_bitonic_subsequence(AvArray *a, AvTracer *t) {
  const int n = av_array_size(a);
  AvArray *rising = av_array(t, "rising", AV_NEW(int, n), n);     // rising[i]: the longest increasing run that ends at a[i]
  AvArray *falling = av_array(t, "falling", AV_NEW(int, n), n);  // falling[i]: the longest decreasing run that starts at a[i]
  int *before = AV_NEW(int, n);  // the element before a[i] in its rising run, or -1
  int *after = AV_NEW(int, n);   // the element after a[i] in its falling run, or -1
  for (int i = 0; i < n; i++) {
    before[i] = -1;
    after[i] = -1;
  }

  // From the left: the longest increasing subsequence ending at each element.
  for (int i = 0; i < n; i++) {
    av_array_pointer(a, "i", i);
    int best = 1;
    for (int j = 0; j < i; j++) {
      if (av_array_less(a, j, i)) {
        int candidate = av_array_get(rising, j) + 1;
        if (candidate > best) {
          best = candidate;
          before[i] = j;
        }
      }
    }
    av_array_set(rising, i, best);
  }

  // From the right: the longest decreasing subsequence starting at each element.
  for (int i = n - 1; i >= 0; i--) {
    av_array_pointer(a, "i", i);
    int best = 1;
    for (int j = i + 1; j < n; j++) {
      if (av_array_less(a, j, i)) {
        int candidate = av_array_get(falling, j) + 1;
        if (candidate > best) {
          best = candidate;
          after[i] = j;
        }
      }
    }
    av_array_set(falling, i, best);
  }
  av_array_pointer(a, "i", -1);

  // Join them at every possible peak; the peak is counted in both, so subtract one.
  AvArray *total = av_array(t, "bitonic", AV_NEW(int, n), n);
  int peak = 0;
  for (int i = 0; i < n; i++) {
    int up = av_array_get(rising, i);
    int down = av_array_get(falling, i);
    av_array_set(total, i, up + down - 1);
    if (av_array_peek(total, i) > av_array_peek(total, peak)) {
      peak = i;
    }
  }
  av_array_mark(total, peak, "done");
  av_array_mark(a, peak, "pivot");
  av_set(t, "longest", av_int(av_array_peek(total, peak)));

  // Walk back down the rising side and forward down the falling side.
  AvInts indices = {0};
  int k = before[peak];
  while (k != -1) {
    av_array_mark(a, k, "path");
    av_push(&indices, k);
    k = before[k];
  }
  for (int lo = 0, hi = indices.len - 1; lo < hi; lo++, hi--) {
    int x = indices.items[lo];
    indices.items[lo] = indices.items[hi];
    indices.items[hi] = x;
  }
  av_push(&indices, peak);
  k = after[peak];
  while (k != -1) {
    av_array_mark(a, k, "path");
    av_push(&indices, k);
    k = after[k];
  }
  return indices;
}

static void run(const AvJson *input, AvTracer *t) {
  AvArray *a = av_array_json(t, "a", av_get(input, "values"));
  longest_bitonic_subsequence(a, t);
}

ALGOVIZ_TOPIC("dynamic-programming/longest-bitonic-subsequence", run);
