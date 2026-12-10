// The k-th smallest of two sorted arrays: compare the (k/2)-th candidates of each and discard up to k/2
// values that cannot be the answer, until k is 1 or one array runs out.
#include <algorithm>
#include <string>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

std::string str(int value) { return std::to_string(value); }

// 1st, 2nd, 3rd, 4th, ..., 11th, 12th, 13th, ..., 21st.
std::string ordinal(int k) {
  if (k % 100 == 11 || k % 100 == 12 || k % 100 == 13) {
    return str(k) + "th";
  }
  switch (k % 10) {
    case 1: return str(k) + "st";
    case 2: return str(k) + "nd";
    case 3: return str(k) + "rd";
    default: return str(k) + "th";
  }
}

// Return the k-th smallest value (k from 1) of the sorted arrays a and b together.
int kth_smallest(TracedArray& a, TracedArray& b, Tracer& t, int k) {
  int i = 0;  // a[..i-1] and b[..j-1] are discarded: all of them are among the k-1 smallest
  int j = 0;
  t.set("k", k);
  a.range("candidates", i, a.size() - 1);
  b.range("candidates", j, b.size() - 1);
  while (true) {
    if (i == a.size()) {
      t.note("a is used up: the answer is the " + ordinal(k) + " value left in b");
      b.mark(j + k - 1, "path");
      return b.get(j + k - 1);
    }
    if (j == b.size()) {
      t.note("b is used up: the answer is the " + ordinal(k) + " value left in a");
      a.mark(i + k - 1, "path");
      return a.get(i + k - 1);
    }
    if (k == 1) {
      int x = a.get(i);
      int y = b.get(j);
      t.note("k is 1: the answer is the smaller of the two front values");
      if (x <= y) {
        a.mark(i, "path");
        return x;
      }
      b.mark(j, "path");
      return y;
    }
    int half = k / 2;
    // Look k/2 values into each array, or at its last value if it is shorter.
    int p = std::min(i + half, a.size()) - 1;
    int q = std::min(j + half, b.size()) - 1;
    a.pointer("probe", p);
    b.pointer("probe", q);
    int x = a.get(p);
    int y = b.get(q);
    if (x <= y) {
      // Only a[i..p-1] and values in b[j..q-1] can come before a[p]: at most k - 2 of them, so a[p]
      // and everything before it are among the k - 1 smallest and none of them is the k-th.
      t.note(str(x) + " <= " + str(y) + ": a[" + str(i) + ".." + str(p) + "] are all among the smallest " +
             str(k - 1) + "; discard them");
      for (int s = i; s <= p; ++s) {
        a.mark(s, "rejected");
      }
      k -= p - i + 1;
      i = p + 1;
      a.range("candidates", i, a.size() - 1);
    } else {
      t.note(str(y) + " < " + str(x) + ": b[" + str(j) + ".." + str(q) + "] are all among the smallest " +
             str(k - 1) + "; discard them");
      for (int s = j; s <= q; ++s) {
        b.mark(s, "rejected");
      }
      k -= q - j + 1;
      j = q + 1;
      b.range("candidates", j, b.size() - 1);
    }
    t.set("k", k);
    a.pointer("probe", -1);
    b.pointer("probe", -1);
  }
}

void run(const Json& input, Tracer& t) {
  TracedArray a = t.array("a", input["a"]);
  TracedArray b = t.array("b", input["b"]);
  kth_smallest(a, b, t, static_cast<int>(input["k"].as_int()));
}

ALGOVIZ_TOPIC("searching/kth-of-two-sorted-arrays", run)

}  // namespace
