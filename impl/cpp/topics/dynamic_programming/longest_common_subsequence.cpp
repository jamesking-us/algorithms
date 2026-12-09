// Longest common subsequence: fill a table of answers for every pair of prefixes.
#include <algorithm>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// One label per row or column: an empty one for the empty prefix, then each character.
std::vector<std::string> labels(const std::string& s) {
  std::vector<std::string> out{""};
  for (char ch : s) {
    out.emplace_back(1, ch);
  }
  return out;
}

// Return a longest string that is a subsequence of both a and b.
std::string longest_common_subsequence(const std::string& a, const std::string& b, Tracer& t) {
  const int n = static_cast<int>(a.size());
  const int m = static_cast<int>(b.size());
  TracedGrid dp = t.table("dp", labels(a), labels(b));
  for (int i = 0; i <= n; i++) {
    dp.set(i, 0, 0);  // an empty prefix shares nothing
  }
  for (int j = 1; j <= m; j++) {
    dp.set(0, j, 0);
  }

  for (int i = 1; i <= n; i++) {
    for (int j = 1; j <= m; j++) {
      if (a[i - 1] == b[j - 1]) {
        int diagonal = dp.get(i - 1, j - 1);
        dp.set(i, j, diagonal + 1);
      } else {
        int above = dp.get(i - 1, j);
        int left = dp.get(i, j - 1);
        dp.set(i, j, std::max(above, left));
      }
    }
  }

  // Walk back from the corner to read off one answer.
  std::string result;
  int i = n;
  int j = m;
  while (i > 0 && j > 0) {
    if (a[i - 1] == b[j - 1]) {
      dp.mark(i, j, "path");
      result.push_back(a[i - 1]);
      i--;
      j--;
    } else if (dp.value(i - 1, j) >= dp.value(i, j - 1)) {
      dp.mark(i, j, "visited");
      i--;
    } else {
      dp.mark(i, j, "visited");
      j--;
    }
  }
  std::reverse(result.begin(), result.end());
  t.set("answer", result);
  return result;
}

void run(const Json& input, Tracer& t) {
  longest_common_subsequence(input["a"].as_string(), input["b"].as_string(), t);
}

ALGOVIZ_TOPIC("dynamic-programming/longest-common-subsequence", run)

}  // namespace
