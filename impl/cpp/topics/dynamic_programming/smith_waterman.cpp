// Smith-Waterman: the best local alignment, the pair of stretches of two strings that line up best.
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

// Find a stretch of a and a stretch of b that line up for the highest score. Return both,
// padded with '-' at the gaps; both are empty if no column scores above zero.
//
// A column of two equal characters scores `match` (positive), two different ones `mismatch`,
// and a character against a gap scores `gap` (both negative).
std::pair<std::string, std::string> smith_waterman(const std::string& a, const std::string& b, int match,
                                                   int mismatch, int gap, Tracer& t) {
  const int n = static_cast<int>(a.size());
  const int m = static_cast<int>(b.size());
  TracedGrid score = t.table("score", labels(a), labels(b));
  for (int i = 0; i <= n; i++) {
    score.set(i, 0, 0);  // an alignment may start anywhere, so nothing comes before it
  }
  for (int j = 1; j <= m; j++) {
    score.set(0, j, 0);
  }

  int best = 0, best_i = 0, best_j = 0;
  t.set("best", best);  // an empty alignment scores zero
  for (int i = 1; i <= n; i++) {
    for (int j = 1; j <= m; j++) {
      const int column = pair(a[i - 1], b[j - 1], match, mismatch);
      const int diagonal = score.get(i - 1, j - 1);
      const int above = score.get(i - 1, j);
      const int left = score.get(i, j - 1);
      const int here = std::max({0, diagonal + column, above + gap, left + gap});  // 0: start afresh after this cell
      score.set(i, j, here);
      if (here > best) {
        if (best > 0) {
          score.mark(best_i, best_j, "idle");
        }
        best = here;
        best_i = i;
        best_j = j;
        score.mark(i, j, "target");
        t.set("best", best);
      }
    }
  }

  // Walk back from the best cell until the score falls to zero: that is where the alignment starts.
  std::string top;
  std::string bottom;
  int i = best_i;
  int j = best_j;
  while (score.value(i, j) > 0) {
    score.mark(i, j, "path");
    const int here = score.value(i, j);
    if (here == score.value(i - 1, j - 1) + pair(a[i - 1], b[j - 1], match, mismatch)) {
      top.push_back(a[i - 1]);
      bottom.push_back(b[j - 1]);
      i--;
      j--;
    } else if (here == score.value(i - 1, j) + gap) {
      top.push_back(a[i - 1]);
      bottom.push_back(GAP);
      i--;
    } else {
      top.push_back(GAP);
      bottom.push_back(b[j - 1]);
      j--;
    }
  }
  std::reverse(top.begin(), top.end());
  std::reverse(bottom.begin(), bottom.end());

  // Show the alignment, one stretch above the other.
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
  smith_waterman(input["a"].as_string(), input["b"].as_string(), static_cast<int>(input["match"].as_int()),
                 static_cast<int>(input["mismatch"].as_int()), static_cast<int>(input["gap"].as_int()), t);
}

ALGOVIZ_TOPIC("dynamic-programming/smith-waterman", run)

}  // namespace
