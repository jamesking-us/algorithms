// Boyer-Moore: compare from the pattern's right end, then slide by the larger of two rules, bad character and good suffix.
#include <algorithm>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

const int SUFFIX = 0, SHIFT = 1;  // the rows of the good-suffix table: one column for each position of the pattern

std::string joined(const std::vector<int>& positions) {
  std::string out;
  for (int position : positions) {
    if (!out.empty()) out += ", ";
    out += std::to_string(position);
  }
  return out;
}

// The characters of the pattern, each once, in order of first appearance.
std::string distinct_characters(const TracedText& pattern) {
  std::string seen;
  for (int k = 0; k < pattern.size(); k++) {
    if (seen.find(pattern.peek(k)) == std::string::npos) seen += pattern.peek(k);
  }
  return seen;
}

// The table column for a character: its own, or the last one if the pattern does not contain it.
int column_of(const std::string& alphabet, char ch) {
  std::size_t index = alphabet.find(ch);
  return static_cast<int>(index != std::string::npos ? index : alphabet.size());
}

// Where each character occurs last in the pattern; -1 for a character it does not contain.
TracedGrid bad_character_table(TracedText& pattern, const std::string& alphabet, Tracer& t) {
  std::vector<std::string> labels;
  for (char ch : alphabet) labels.emplace_back(1, ch);
  labels.emplace_back("other");
  TracedGrid last = t.table("last", {"last"}, labels);
  last.set(0, static_cast<int>(alphabet.size()), -1);
  for (int k = 0; k < pattern.size(); k++) {
    char ch = pattern.get(k);
    last.set(0, column_of(alphabet, ch), k);  // a later occurrence overwrites an earlier one
  }
  return last;
}

// How far the pattern may slide when the comparison fails at position j, after the part right of j matched.
//
// Row `suffix` holds, for each position i, the length of the longest stretch ending at i
// that is also a suffix of the pattern. Row `shift` is worked out from it.
TracedGrid good_suffix_table(TracedText& pattern, Tracer& t) {
  int m = pattern.size();
  std::vector<std::string> labels;
  for (char ch : pattern.str()) labels.emplace_back(1, ch);
  TracedGrid table = t.table("good suffix", {"suffix", "shift"}, labels);
  table.set(SUFFIX, m - 1, m);
  for (int i = m - 2; i >= 0; i--) {
    int length = 0;  // compared directly; it can be done in linear time, as for the Z algorithm
    while (length <= i && pattern.equal(i - length, pattern, m - 1 - length)) length++;
    table.set(SUFFIX, i, length);
  }

  // No other copy of the matched part: slide until the longest prefix of the pattern that is
  // also a suffix of it (a border) lines up with the end of the matched part, or past it all.
  int j = 0;
  for (int border = m - 1; border >= 0; border--) {
    if (border == 0 || table.get(SUFFIX, border - 1) == border) {
      while (j < m - border) {  // the matched part, m - 1 - j characters, is at least as long as the border
        table.set(SHIFT, j, m - border);
        j++;
      }
    }
  }

  // Another copy of the matched suffix ends at i: slide it under the text that matched.
  // Copies nearer the end come later and give smaller shifts, so they win.
  for (int i = 0; i < m - 1; i++) {
    int length = table.get(SUFFIX, i);
    table.set(SHIFT, m - 1 - length, m - 1 - i);
  }
  return table;
}

// Every position of the text at which the pattern occurs.
std::vector<int> find_all(TracedText& text, TracedText& pattern, const std::string& alphabet, TracedGrid& last,
                          TracedGrid& good, Tracer& t) {
  int n = text.size();
  int m = pattern.size();
  std::vector<int> found;
  int start = 0;
  while (start + m <= n) {
    pattern.align(text, start);
    int j = m - 1;
    while (j >= 0 && text.equal(start + j, pattern, j)) j--;  // right to left
    if (j < 0) {
      found.push_back(start);
      for (int i = start; i < start + m; i++) text.mark(i, "done");
      t.set("matches", joined(found));
      start += good.get(SHIFT, 0);
      continue;
    }
    // The text character that failed: line it up with its last occurrence in the pattern.
    char ch = text.get(start + j);
    int bad_shift = j - last.get(0, column_of(alphabet, ch));  // zero or negative if that occurrence is to the right
    int good_shift = good.get(SHIFT, j);
    t.set("bad character", bad_shift);
    t.set("good suffix", good_shift);
    start += std::max(bad_shift, good_shift);
  }
  return found;
}

void run(const Json& input, Tracer& t) {
  TracedText text = t.text("text", input["text"].as_string());
  TracedText pattern = t.text("pattern", input["pattern"].as_string());
  std::string alphabet = distinct_characters(pattern);
  TracedGrid last = bad_character_table(pattern, alphabet, t);
  TracedGrid good = good_suffix_table(pattern, t);
  std::vector<int> found = find_all(text, pattern, alphabet, last, good, t);
  if (found.empty()) t.note("The pattern does not occur in the text");
}

ALGOVIZ_TOPIC("strings/boyer-moore", run)

}  // namespace
