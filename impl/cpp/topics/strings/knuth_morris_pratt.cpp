// Knuth-Morris-Pratt: find a pattern without ever moving backwards in the text.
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

// One column label per character.
std::vector<std::string> characters(const std::string& s) {
  std::vector<std::string> out;
  for (char ch : s) out.emplace_back(1, ch);
  return out;
}

// For every prefix of the pattern, the length of its longest border.
//
// A border of a string is a proper prefix of it that is also a suffix of it: ABAB has the
// border AB. Entry k of the table is about the prefix that ends at pattern[k].
TracedGrid failure_function(TracedText& pattern, Tracer& t) {
  int m = pattern.size();
  TracedGrid failure = t.table("failure", {"border"}, characters(pattern.str()));
  failure.set(0, 0, 0);  // one character has no proper prefix
  int length = 0;  // the border of pattern[0..k-1] that pattern[k] may extend
  int k = 1;
  while (k < m) {
    if (pattern.equal(k, pattern, length)) {
      length++;
      failure.set(0, k, length);
      k++;
      pattern.range("prefix", 0, length - 1);
      pattern.range("suffix", k - length, k - 1);
    } else if (length > 0) {
      length = failure.get(0, length - 1);  // try the next shorter border
      pattern.range("prefix", 0, length - 1);
      pattern.range("suffix", k - length, k - 1);
    } else {
      failure.set(0, k, 0);
      k++;
    }
  }
  if (length > 0) {
    pattern.range("prefix", 0, -1);
    pattern.range("suffix", 0, -1);
  }
  return failure;
}

// Every position of the text at which the pattern occurs.
std::vector<int> find_all(TracedText& text, TracedText& pattern, TracedGrid& failure, Tracer& t) {
  int n = text.size();
  int m = pattern.size();
  std::vector<int> found;
  int i = 0;  // the next character of the text to look at; it never moves back
  int j = 0;  // how many characters of the pattern match the text just before i
  text.pointer("i", i);
  pattern.pointer("j", j);
  while (n - i >= m - j) {  // the rest of the pattern still fits in the rest of the text
    pattern.align(text, i - j);
    while (j < m && text.equal(i, pattern, j)) {
      i++;
      j++;
      text.pointer("i", i);
      pattern.pointer("j", j);
    }
    if (j == m) {
      found.push_back(i - m);
      for (int position = i - m; position < i; position++) text.mark(position, "done");
      t.set("matches", joined(found));
    }
    if (j > 0) {
      j = failure.get(0, j - 1);  // what matched ends with a border: keep that much
      pattern.pointer("j", j);
    } else {
      i++;  // not even the first character matched
      text.pointer("i", i);
    }
  }
  return found;
}

void run(const Json& input, Tracer& t) {
  TracedText text = t.text("text", input["text"].as_string());
  TracedText pattern = t.text("pattern", input["pattern"].as_string());
  TracedGrid failure = failure_function(pattern, t);
  std::vector<int> found = find_all(text, pattern, failure, t);
  if (found.empty()) t.note("The pattern does not occur in the text");
}

ALGOVIZ_TOPIC("strings/knuth-morris-pratt", run)

}  // namespace
