// The k-th smallest of two sorted arrays: compare the (k/2)-th candidates of each and discard up to k/2
// values that cannot be the answer, until k is 1 or one array runs out.
#include "algoviz/topic.h"

static int min_int(int a, int b) { return a < b ? a : b; }

// 1st, 2nd, 3rd, 4th, ..., 11th, 12th, 13th, ..., 21st.
static const char *ordinal(int k) {
  if (k % 100 == 11 || k % 100 == 12 || k % 100 == 13) {
    return av_format("%dth", k);
  }
  switch (k % 10) {
    case 1: return av_format("%dst", k);
    case 2: return av_format("%dnd", k);
    case 3: return av_format("%drd", k);
    default: return av_format("%dth", k);
  }
}

// Return the k-th smallest value (k from 1) of the sorted arrays a and b together.
static int kth_smallest(AvArray *a, AvArray *b, AvTracer *t, int k) {
  int i = 0;  // a[..i-1] and b[..j-1] are discarded: all of them are among the k-1 smallest
  int j = 0;
  av_set(t, "k", av_int(k));
  av_array_range(a, "candidates", i, av_array_size(a) - 1);
  av_array_range(b, "candidates", j, av_array_size(b) - 1);
  while (true) {
    if (i == av_array_size(a)) {
      av_notef(t, "a is used up: the answer is the %s value left in b", ordinal(k));
      av_array_mark(b, j + k - 1, "path");
      return av_array_get(b, j + k - 1);
    }
    if (j == av_array_size(b)) {
      av_notef(t, "b is used up: the answer is the %s value left in a", ordinal(k));
      av_array_mark(a, i + k - 1, "path");
      return av_array_get(a, i + k - 1);
    }
    if (k == 1) {
      int x = av_array_get(a, i);
      int y = av_array_get(b, j);
      av_note(t, "k is 1: the answer is the smaller of the two front values");
      if (x <= y) {
        av_array_mark(a, i, "path");
        return x;
      }
      av_array_mark(b, j, "path");
      return y;
    }
    int half = k / 2;
    // Look k/2 values into each array, or at its last value if it is shorter.
    int p = min_int(i + half, av_array_size(a)) - 1;
    int q = min_int(j + half, av_array_size(b)) - 1;
    av_array_pointer(a, "probe", p);
    av_array_pointer(b, "probe", q);
    int x = av_array_get(a, p);
    int y = av_array_get(b, q);
    if (x <= y) {
      // Only a[i..p-1] and values in b[j..q-1] can come before a[p]: at most k - 2 of them, so a[p]
      // and everything before it are among the k - 1 smallest and none of them is the k-th.
      av_notef(t, "%d <= %d: a[%d..%d] are all among the smallest %d; discard them", x, y, i, p, k - 1);
      for (int s = i; s <= p; ++s) {
        av_array_mark(a, s, "rejected");
      }
      k -= p - i + 1;
      i = p + 1;
      av_array_range(a, "candidates", i, av_array_size(a) - 1);
    } else {
      av_notef(t, "%d < %d: b[%d..%d] are all among the smallest %d; discard them", y, x, j, q, k - 1);
      for (int s = j; s <= q; ++s) {
        av_array_mark(b, s, "rejected");
      }
      k -= q - j + 1;
      j = q + 1;
      av_array_range(b, "candidates", j, av_array_size(b) - 1);
    }
    av_set(t, "k", av_int(k));
    av_array_pointer(a, "probe", -1);
    av_array_pointer(b, "probe", -1);
  }
}

static void run(const AvJson *input, AvTracer *t) {
  AvArray *a = av_array_json(t, "a", av_get(input, "a"));
  AvArray *b = av_array_json(t, "b", av_get(input, "b"));
  kth_smallest(a, b, t, (int)av_get_int(input, "k"));
}

ALGOVIZ_TOPIC("searching/kth-of-two-sorted-arrays", run);
