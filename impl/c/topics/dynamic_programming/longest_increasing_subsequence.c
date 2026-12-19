// Longest increasing subsequence, the quadratic way: extend the best run that ends earlier.
#include "algoviz/topic.h"

// Return the indices of a longest strictly increasing subsequence of a.
static AvInts longest_increasing_subsequence(AvArray *a, AvTracer *t) {
  const int n = av_array_size(a);
  AvArray *length = av_array(t, "length", AV_NEW(int, n), n);  // length[i]: the longest increasing run that ends at a[i]
  int *previous = AV_NEW(int, n);  // the element before a[i] in that run, or -1 if a[i] starts it
  for (int i = 0; i < n; i++) previous[i] = -1;
  int longest = 0;
  int last = -1;

  for (int i = 0; i < n; i++) {
    av_array_pointer(a, "i", i);
    int best = 1;  // a[i] on its own
    for (int j = 0; j < i; j++) {
      if (av_array_less(a, j, i)) {
        int candidate = av_array_get(length, j) + 1;  // put a[i] after the best run ending at a[j]
        if (candidate > best) {
          best = candidate;
          previous[i] = j;
        }
      }
    }
    av_array_set(length, i, best);
    if (best > longest) {
      longest = best;
      last = i;
    }
  }
  av_set(t, "longest", av_int(longest));

  // Walk back through the links from the end of the longest run.
  AvInts indices = {0};
  int k = last;
  while (k != -1) {
    av_array_mark(a, k, "path");
    av_push(&indices, k);
    k = previous[k];
  }
  for (int lo = 0, hi = indices.len - 1; lo < hi; lo++, hi--) {
    int x = indices.items[lo];
    indices.items[lo] = indices.items[hi];
    indices.items[hi] = x;
  }
  return indices;
}

static void run(const AvJson *input, AvTracer *t) {
  AvArray *a = av_array_json(t, "a", av_get(input, "values"));
  longest_increasing_subsequence(a, t);
}

ALGOVIZ_TOPIC("dynamic-programming/longest-increasing-subsequence", run);
