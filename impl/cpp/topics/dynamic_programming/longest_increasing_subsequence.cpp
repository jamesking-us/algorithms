// Longest increasing subsequence, the quadratic way: extend the best run that ends earlier.
#include <algorithm>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// Return the indices of a longest strictly increasing subsequence of a.
std::vector<int> longest_increasing_subsequence(TracedArray& a, Tracer& t) {
  const int n = a.size();
  TracedArray length = t.array("length", std::vector<int>(n, 0));  // length[i]: the longest increasing run that ends at a[i]
  std::vector<int> previous(n, -1);  // the element before a[i] in that run, or -1 if a[i] starts it
  int longest = 0;
  int last = -1;

  for (int i = 0; i < n; i++) {
    a.pointer("i", i);
    int best = 1;  // a[i] on its own
    for (int j = 0; j < i; j++) {
      if (a.less(j, i)) {
        int candidate = length.get(j) + 1;  // put a[i] after the best run ending at a[j]
        if (candidate > best) {
          best = candidate;
          previous[i] = j;
        }
      }
    }
    length.set(i, best);
    if (best > longest) {
      longest = best;
      last = i;
    }
  }
  t.set("longest", longest);

  // Walk back through the links from the end of the longest run.
  std::vector<int> indices;
  int k = last;
  while (k != -1) {
    a.mark(k, "path");
    indices.push_back(k);
    k = previous[k];
  }
  std::reverse(indices.begin(), indices.end());
  return indices;
}

void run(const Json& input, Tracer& t) {
  TracedArray a = t.array("a", input["values"]);
  longest_increasing_subsequence(a, t);
}

ALGOVIZ_TOPIC("dynamic-programming/longest-increasing-subsequence", run)

}  // namespace
