// Boyer-Moore-Horspool: compare from the pattern's right end, and let one text character say how far to slide.
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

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

// How far the pattern may slide when a given character of the text is under its last position.
//
// A character that occurs in the pattern, not counting the pattern's last position, slides
// the pattern until its rightmost such occurrence is under that text character. Any other
// character lets the pattern slide past it: the whole length.
TracedGrid shift_table(TracedText& pattern, const std::string& alphabet, Tracer& t) {
  int m = pattern.size();
  std::vector<std::string> labels;
  for (char ch : alphabet) labels.emplace_back(1, ch);
  labels.emplace_back("other");
  TracedGrid shift = t.table("shift", {"shift"}, labels);
  for (int column = 0; column < static_cast<int>(labels.size()); column++) {
    shift.set(0, column, m);
  }
  for (int k = 0; k < m - 1; k++) {
    char ch = pattern.get(k);
    shift.set(0, column_of(alphabet, ch), m - 1 - k);  // a later occurrence overwrites an earlier one
  }
  return shift;
}

// Every position of the text at which the pattern occurs.
std::vector<int> find_all(TracedText& text, TracedText& pattern, const std::string& alphabet, TracedGrid& shift,
                          Tracer& t) {
  int n = text.size();
  int m = pattern.size();
  std::vector<int> found;
  int start = 0;
  while (start + m <= n) {
    pattern.align(text, start);
    int k = m - 1;
    while (k >= 0 && text.equal(start + k, pattern, k)) k--;  // right to left
    if (k < 0) {
      found.push_back(start);
      for (int i = start; i < start + m; i++) text.mark(i, "done");
      t.set("matches", joined(found));
    }
    char last = text.get(start + m - 1);  // the text character under the pattern's last position
    start += shift.get(0, column_of(alphabet, last));
  }
  return found;
}

void run(const Json& input, Tracer& t) {
  TracedText text = t.text("text", input["text"].as_string());
  TracedText pattern = t.text("pattern", input["pattern"].as_string());
  std::string alphabet = distinct_characters(pattern);
  TracedGrid shift = shift_table(pattern, alphabet, t);
  std::vector<int> found = find_all(text, pattern, alphabet, shift, t);
  if (found.empty()) t.note("The pattern does not occur in the text");
}

ALGOVIZ_TOPIC("strings/boyer-moore-horspool", run)

}  // namespace
