// Shortest common supersequence: the shortest string that contains two strings as subsequences.
#include <algorithm>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// One label per row or column: each character, then an empty one for the empty suffix.
std::vector<std::string> labels(const std::string& s) {
  std::vector<std::string> out;
  for (char ch : s) {
    out.emplace_back(1, ch);
  }
  out.emplace_back("");
  return out;
}

// Return a shortest string that has both a and b as subsequences.
//
// Characters the two share in a longest common subsequence are written once; every other
// character is written on its own. So the answer is len(a) + len(b) - LCS characters long.
std::string shortest_common_supersequence(const std::string& a, const std::string& b, Tracer& t) {
  const int n = static_cast<int>(a.size());
  const int m = static_cast<int>(b.size());
  // lcs[i][j]: the longest common subsequence of the suffixes a[i:] and b[j:]. The last row and
  // column stand for an empty suffix.
  TracedGrid lcs = t.table("lcs", labels(a), labels(b));
  for (int i = 0; i <= n; i++) {
    lcs.set(i, m, 0);
  }
  for (int j = 0; j < m; j++) {
    lcs.set(n, j, 0);
  }
  for (int i = n - 1; i >= 0; i--) {
    for (int j = m - 1; j >= 0; j--) {
      if (a[i] == b[j]) {
        const int diagonal = lcs.get(i + 1, j + 1);
        lcs.set(i, j, diagonal + 1);
      } else {
        const int below = lcs.get(i + 1, j);
        const int right = lcs.get(i, j + 1);
        lcs.set(i, j, std::max(below, right));
      }
    }
  }
  t.set("lcs", lcs.value(0, 0));

  // Walk forward from the top-left corner, writing the supersequence as we go.
  TracedText first = t.text("a", a);
  TracedText second = t.text("b", b);
  TracedText out = t.text("result", "");
  int i = 0;
  int j = 0;
  while (i < n || j < m) {
    lcs.mark(i, j, "path");
    if (i < n && j < m && a[i] == b[j]) {
      out.append(std::string(1, a[i]));  // a shared character, written once for both
      out.mark(out.size() - 1, "path");
      first.mark(i, "path");
      second.mark(j, "path");
      i++;
      j++;
    } else if (j == m || (i < n && lcs.value(i + 1, j) >= lcs.value(i, j + 1))) {
      out.append(std::string(1, a[i]));  // a[i] is not in the common part that is left: write it alone
      first.mark(i, "visited");
      i++;
    } else {
      out.append(std::string(1, b[j]));
      second.mark(j, "visited");
      j++;
    }
  }
  lcs.mark(n, m, "path");
  t.set("length", out.size());
  return out.str();
}

void run(const Json& input, Tracer& t) {
  shortest_common_supersequence(input["a"].as_string(), input["b"].as_string(), t);
}

ALGOVIZ_TOPIC("dynamic-programming/shortest-common-supersequence", run)

}  // namespace
