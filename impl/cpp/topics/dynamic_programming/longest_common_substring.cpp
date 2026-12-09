// Longest common substring: the longest run of characters that appears, unbroken, in both strings.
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

// Return a longest string that is a substring of both a and b; the first found if several tie.
std::string longest_common_substring(const std::string& a, const std::string& b, Tracer& t) {
  const int n = static_cast<int>(a.size());
  const int m = static_cast<int>(b.size());
  TracedGrid dp = t.table("dp", labels(a), labels(b));  // dp[i][j]: the longest common run ending at a[i-1] and b[j-1]
  for (int i = 0; i <= n; i++) {
    dp.set(i, 0, 0);  // an empty prefix ends no run
  }
  for (int j = 1; j <= m; j++) {
    dp.set(0, j, 0);
  }

  int best = 0;
  int best_i = 0;
  int best_j = 0;
  for (int i = 1; i <= n; i++) {
    for (int j = 1; j <= m; j++) {
      if (a[i - 1] == b[j - 1]) {
        int diagonal = dp.get(i - 1, j - 1);
        dp.set(i, j, diagonal + 1);  // the run ending one step back grows by this character
        if (diagonal + 1 > best) {
          if (best > 0) {
            dp.mark(best_i, best_j, "idle");
          }
          best = diagonal + 1;
          best_i = i;
          best_j = j;
          dp.mark(i, j, "target");
          t.set("longest", best);
        }
      } else {
        dp.set(i, j, 0);  // a mismatch breaks every run here
      }
    }
  }

  if (best == 0) {
    t.note("The strings share no character, so the longest common substring is empty");
  }
  // The run is the diagonal that ends at the best cell.
  for (int k = 0; k < best; k++) {
    dp.mark(best_i - k, best_j - k, "path");
  }
  std::string answer = a.substr(static_cast<std::size_t>(best_i - best), static_cast<std::size_t>(best));
  t.set("answer", answer);
  return answer;
}

void run(const Json& input, Tracer& t) {
  longest_common_substring(input["a"].as_string(), input["b"].as_string(), t);
}

ALGOVIZ_TOPIC("dynamic-programming/longest-common-substring", run)

}  // namespace
