// Longest bitonic subsequence: the longest run that rises and then falls, from two passes of LIS.
#include <algorithm>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// Return the indices of a longest subsequence of a that strictly increases and then strictly decreases.
std::vector<int> longest_bitonic_subsequence(TracedArray& a, Tracer& t) {
  const int n = a.size();
  TracedArray rising = t.array("rising", std::vector<int>(n, 0));    // rising[i]: the longest increasing run that ends at a[i]
  TracedArray falling = t.array("falling", std::vector<int>(n, 0));  // falling[i]: the longest decreasing run that starts at a[i]
  std::vector<int> before(n, -1);  // the element before a[i] in its rising run, or -1
  std::vector<int> after(n, -1);   // the element after a[i] in its falling run, or -1

  // From the left: the longest increasing subsequence ending at each element.
  for (int i = 0; i < n; i++) {
    a.pointer("i", i);
    int best = 1;
    for (int j = 0; j < i; j++) {
      if (a.less(j, i)) {
        int candidate = rising.get(j) + 1;
        if (candidate > best) {
          best = candidate;
          before[i] = j;
        }
      }
    }
    rising.set(i, best);
  }

  // From the right: the longest decreasing subsequence starting at each element.
  for (int i = n - 1; i >= 0; i--) {
    a.pointer("i", i);
    int best = 1;
    for (int j = i + 1; j < n; j++) {
      if (a.less(j, i)) {
        int candidate = falling.get(j) + 1;
        if (candidate > best) {
          best = candidate;
          after[i] = j;
        }
      }
    }
    falling.set(i, best);
  }
  a.pointer("i", -1);

  // Join them at every possible peak; the peak is counted in both, so subtract one.
  TracedArray total = t.array("bitonic", std::vector<int>(n, 0));
  int peak = 0;
  for (int i = 0; i < n; i++) {
    int up = rising.get(i);
    int down = falling.get(i);
    total.set(i, up + down - 1);
    if (total.peek(i) > total.peek(peak)) {
      peak = i;
    }
  }
  total.mark(peak, "done");
  a.mark(peak, "pivot");
  t.set("longest", total.peek(peak));

  // Walk back down the rising side and forward down the falling side.
  std::vector<int> indices;
  int k = before[peak];
  while (k != -1) {
    a.mark(k, "path");
    indices.push_back(k);
    k = before[k];
  }
  std::reverse(indices.begin(), indices.end());
  indices.push_back(peak);
  k = after[peak];
  while (k != -1) {
    a.mark(k, "path");
    indices.push_back(k);
    k = after[k];
  }
  return indices;
}

void run(const Json& input, Tracer& t) {
  TracedArray a = t.array("a", input["values"]);
  longest_bitonic_subsequence(a, t);
}

ALGOVIZ_TOPIC("dynamic-programming/longest-bitonic-subsequence", run)

}  // namespace
