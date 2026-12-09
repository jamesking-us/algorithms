// Longest palindromic subsequence: fill a table of answers for every substring, shortest first.
#include <algorithm>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// One label per character.
std::vector<std::string> labels(const std::string& s) {
  std::vector<std::string> out;
  for (char ch : s) {
    out.emplace_back(1, ch);
  }
  return out;
}

// Return a longest subsequence of s that reads the same forwards and backwards.
std::string longest_palindromic_subsequence(const std::string& s, Tracer& t) {
  const int n = static_cast<int>(s.size());
  TracedText text = t.text("text", s);
  TracedGrid dp = t.table("dp", labels(s), labels(s));  // dp[i][j]: the longest palindromic subsequence of s[i..j]
  for (int i = 0; i < n; i++) {
    dp.set(i, i, 1);  // one character is a palindrome on its own
  }

  for (int length = 2; length <= n; length++) {
    t.set("length", length);
    for (int i = 0; i + length <= n; i++) {
      int j = i + length - 1;
      text.range("window", i, j);
      if (text.equal(i, text, j)) {
        if (length == 2) {
          dp.set(i, j, 2);  // two equal characters with nothing between them
        } else {
          int inside = dp.get(i + 1, j - 1);
          dp.set(i, j, inside + 2);  // the two ends wrap the best palindrome inside
        }
      } else {
        int below = dp.get(i + 1, j);  // leave out the first character
        int left = dp.get(i, j - 1);   // leave out the last character
        dp.set(i, j, std::max(below, left));
      }
    }
  }
  text.range("window", 1, 0);
  if (n == 0) {
    return "";
  }
  t.set("longest", dp.value(0, n - 1));

  // Walk back from the top right corner: matching ends are kept, other characters dropped.
  std::string front;
  std::string middle;
  int i = 0;
  int j = n - 1;
  while (i <= j) {
    if (i == j) {
      dp.mark(i, j, "path");
      text.mark(i, "path");
      middle = std::string(1, s[i]);
      break;
    }
    if (s[i] == s[j]) {
      dp.mark(i, j, "path");
      text.mark(i, "path");
      text.mark(j, "path");
      front.push_back(s[i]);
      i++;
      j--;
    } else if (dp.value(i + 1, j) >= dp.value(i, j - 1)) {
      dp.mark(i, j, "visited");
      text.mark(i, "rejected");
      i++;
    } else {
      dp.mark(i, j, "visited");
      text.mark(j, "rejected");
      j--;
    }
  }
  std::string answer = front + middle + std::string(front.rbegin(), front.rend());
  t.set("answer", answer);
  return answer;
}

void run(const Json& input, Tracer& t) { longest_palindromic_subsequence(input["text"].as_string(), t); }

ALGOVIZ_TOPIC("dynamic-programming/longest-palindromic-subsequence", run)

}  // namespace
