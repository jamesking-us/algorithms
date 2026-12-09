// Needleman-Wunsch: the best global alignment of two strings under match, mismatch and gap scores.
#include <algorithm>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

const char GAP = '-';

// One label per row or column: an empty one for the empty prefix, then each character.
std::vector<std::string> labels(const std::string& s) {
  std::vector<std::string> out{""};
  for (char ch : s) {
    out.emplace_back(1, ch);
  }
  return out;
}

// The score of a column that holds the characters x and y.
int pair(char x, char y, int match, int mismatch) { return x == y ? match : mismatch; }

// Line up all of a with all of b for the highest score. Return both, padded with '-' at the gaps.
//
// A column of two equal characters scores `match`, two different ones `mismatch`, and a
// character against a gap scores `gap` (usually negative).
std::pair<std::string, std::string> needleman_wunsch(const std::string& a, const std::string& b, int match,
                                                     int mismatch, int gap, Tracer& t) {
  const int n = static_cast<int>(a.size());
  const int m = static_cast<int>(b.size());
  TracedGrid score = t.table("score", labels(a), labels(b));
  for (int i = 0; i <= n; i++) {
    score.set(i, 0, i * gap);  // the first i characters of a, all against gaps
  }
  for (int j = 1; j <= m; j++) {
    score.set(0, j, j * gap);
  }

  for (int i = 1; i <= n; i++) {
    for (int j = 1; j <= m; j++) {
      const int column = pair(a[i - 1], b[j - 1], match, mismatch);
      const int diagonal = score.get(i - 1, j - 1);  // a[i - 1] against b[j - 1]
      const int above = score.get(i - 1, j);         // a[i - 1] against a gap
      const int left = score.get(i, j - 1);          // b[j - 1] against a gap
      score.set(i, j, std::max({diagonal + column, above + gap, left + gap}));
    }
  }
  t.set("score", score.value(n, m));

  // Walk back from the corner, each time to a neighbour the score came from.
  std::string top;
  std::string bottom;
  int i = n;
  int j = m;
  score.mark(i, j, "path");
  while (i > 0 || j > 0) {
    const int here = score.value(i, j);
    if (i > 0 && j > 0 && here == score.value(i - 1, j - 1) + pair(a[i - 1], b[j - 1], match, mismatch)) {
      top.push_back(a[i - 1]);
      bottom.push_back(b[j - 1]);
      i--;
      j--;
    } else if (i > 0 && here == score.value(i - 1, j) + gap) {
      top.push_back(a[i - 1]);
      bottom.push_back(GAP);
      i--;
    } else {
      top.push_back(GAP);
      bottom.push_back(b[j - 1]);
      j--;
    }
    score.mark(i, j, "path");
  }
  std::reverse(top.begin(), top.end());
  std::reverse(bottom.begin(), bottom.end());

  // Show the alignment, one string above the other.
  TracedText upper = t.text("aligned a", top);
  TracedText lower = t.text("aligned b", bottom);
  lower.align(upper, 0);
  for (int k = 0; k < static_cast<int>(top.size()); k++) {
    if (top[k] == bottom[k]) {
      upper.mark(k, "done");
      lower.mark(k, "done");
    } else if (top[k] != GAP && bottom[k] != GAP) {
      upper.mark(k, "rejected");
      lower.mark(k, "rejected");
    }
  }
  return {top, bottom};
}

void run(const Json& input, Tracer& t) {
  t.legend("done", "Match");
  t.legend("rejected", "Mismatch");
  needleman_wunsch(input["a"].as_string(), input["b"].as_string(), static_cast<int>(input["match"].as_int()),
                   static_cast<int>(input["mismatch"].as_int()), static_cast<int>(input["gap"].as_int()), t);
}

ALGOVIZ_TOPIC("dynamic-programming/needleman-wunsch", run)

}  // namespace
