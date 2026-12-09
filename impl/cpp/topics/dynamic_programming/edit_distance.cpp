// Edit distance (Levenshtein): the fewest single-character edits that turn one string into another.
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

// Line a up with b using the fewest edits. Return both strings, padded with '-' at the gaps.
//
// A column holding two equal characters is a match and costs nothing. Two different
// characters are a replacement, a gap under a character is a deletion, and a gap above a
// character is an insertion.
std::pair<std::string, std::string> edit_distance(const std::string& a, const std::string& b, Tracer& t) {
  const int n = static_cast<int>(a.size());
  const int m = static_cast<int>(b.size());
  TracedGrid dp = t.table("dp", labels(a), labels(b));
  for (int i = 0; i <= n; i++) {
    dp.set(i, 0, i);  // delete all i characters
  }
  for (int j = 1; j <= m; j++) {
    dp.set(0, j, j);  // insert all j characters
  }

  for (int i = 1; i <= n; i++) {
    for (int j = 1; j <= m; j++) {
      if (a[i - 1] == b[j - 1]) {
        int diagonal = dp.get(i - 1, j - 1);
        dp.set(i, j, diagonal);  // the characters match: no edit
      } else {
        int diagonal = dp.get(i - 1, j - 1);  // replace
        int above = dp.get(i - 1, j);  // delete
        int left = dp.get(i, j - 1);  // insert
        dp.set(i, j, 1 + std::min({diagonal, above, left}));
      }
    }
  }
  t.set("distance", dp.value(n, m));

  // Walk back from the corner. Each step that costs an edit is on the path.
  std::string top;
  std::string bottom;
  int i = n;
  int j = m;
  while (i > 0 || j > 0) {
    if (i > 0 && j > 0 && a[i - 1] == b[j - 1]) {
      dp.mark(i, j, "visited");  // match: keep the character
      top.push_back(a[i - 1]);
      bottom.push_back(b[j - 1]);
      i--;
      j--;
    } else if (i > 0 && j > 0 && dp.value(i, j) == dp.value(i - 1, j - 1) + 1) {
      dp.mark(i, j, "path");  // replace a[i - 1] with b[j - 1]
      top.push_back(a[i - 1]);
      bottom.push_back(b[j - 1]);
      i--;
      j--;
    } else if (i > 0 && dp.value(i, j) == dp.value(i - 1, j) + 1) {
      dp.mark(i, j, "path");  // delete a[i - 1]
      top.push_back(a[i - 1]);
      bottom.push_back(GAP);
      i--;
    } else {
      dp.mark(i, j, "path");  // insert b[j - 1]
      top.push_back(GAP);
      bottom.push_back(b[j - 1]);
      j--;
    }
  }
  std::reverse(top.begin(), top.end());
  std::reverse(bottom.begin(), bottom.end());
  return {top, bottom};
}

void run(const Json& input, Tracer& t) {
  edit_distance(input["a"].as_string(), input["b"].as_string(), t);
}

ALGOVIZ_TOPIC("dynamic-programming/edit-distance", run)

}  // namespace
