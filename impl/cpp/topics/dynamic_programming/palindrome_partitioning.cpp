// Palindrome partitioning: cut a string into the fewest pieces that each read the same both ways.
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

// Return the pieces of a split of s into palindromes that uses the fewest cuts.
std::vector<std::string> palindrome_partitioning(const std::string& s, Tracer& t) {
  const int n = static_cast<int>(s.size());
  TracedText text = t.text("text", s);
  // palindrome[i][j]: 1 if s[i..j] is a palindrome
  TracedGrid palindrome = t.table("palindrome", labels(s), labels(s));
  // cuts[j]: the fewest cuts that split s[0..j] into palindromes
  TracedGrid cuts = t.table("cuts", {"fewest"}, labels(s));
  std::vector<int> start(static_cast<std::size_t>(n), 0);  // where the last piece of that best split begins

  // A substring is a palindrome when its ends match and what lies between them is one.
  for (int length = 1; length <= n; length++) {
    for (int i = 0; i + length <= n; i++) {
      int j = i + length - 1;
      if (!text.equal(i, text, j)) {
        palindrome.set(i, j, 0);
      } else if (length <= 2) {
        palindrome.set(i, j, 1);  // nothing lies between the ends
      } else {
        int inside = palindrome.get(i + 1, j - 1);
        palindrome.set(i, j, inside);
      }
    }
  }

  // The last piece of a split of s[0..j] is some palindrome s[i..j]; before it comes a shorter prefix.
  for (int j = 0; j < n; j++) {
    text.range("piece", 0, j);
    int whole = palindrome.get(0, j);
    if (whole == 1) {
      cuts.set(0, j, 0);  // the whole prefix is a palindrome: no cut needed
      continue;
    }
    int best = -1;
    for (int i = 1; i <= j; i++) {
      text.range("piece", i, j);
      if (palindrome.get(i, j) == 1) {
        int before = cuts.get(0, i - 1);
        if (best == -1 || before + 1 < best) {
          best = before + 1;
          start[static_cast<std::size_t>(j)] = i;
        }
      }
    }
    cuts.set(0, j, best);
  }
  text.range("piece", 1, 0);
  if (n == 0) {
    return {};
  }
  t.set("fewest cuts", cuts.value(0, n - 1));

  // Walk back: each step takes off the last piece of the best split.
  std::vector<std::string> pieces;
  int j = n - 1;
  while (j >= 0) {
    int i = start[static_cast<std::size_t>(j)];
    cuts.mark(0, j, "path");
    palindrome.mark(i, j, "path");
    pieces.push_back(s.substr(static_cast<std::size_t>(i), static_cast<std::size_t>(j - i + 1)));
    j = i - 1;
  }
  std::reverse(pieces.begin(), pieces.end());
  std::string joined;
  for (std::size_t k = 0; k < pieces.size(); k++) {
    joined += (k == 0 ? "" : " | ") + pieces[k];
  }
  t.set("pieces", joined);
  return pieces;
}

void run(const Json& input, Tracer& t) { palindrome_partitioning(input["text"].as_string(), t); }

ALGOVIZ_TOPIC("dynamic-programming/palindrome-partitioning", run)

}  // namespace
