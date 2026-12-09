// Z algorithm: for every position of a string, how far the text from there on agrees with the string's start.
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

const char SEPARATOR = '$';  // must occur in neither the pattern nor the text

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

// z[i] is the length of the longest stretch starting at i that is also a prefix of s.
//
// z[0] is left empty: the whole string agrees with itself and that says nothing.
TracedGrid z_array(TracedText& s, Tracer& t) {
  int n = s.size();
  TracedGrid z = t.table("z", {"z"}, characters(s.str()));
  int left = 0;  // the Z-box s[left..right] is a copy of the prefix s[0..right-left],
  int right = 0;  // and of all such copies found so far it is the one that reaches furthest right
  for (int i = 1; i < n; i++) {
    s.pointer("i", i);
    int length = 0;
    if (i <= right) {
      // Inside the box, position i looks like position i - left of the prefix.
      int mirrored = z.get(0, i - left);
      if (mirrored < right - i + 1) {
        z.set(0, i, mirrored);  // that stretch ends inside the box: nothing to compare
        continue;
      }
      length = right - i + 1;  // it reaches the end of the box: carry on from there
    }
    while (i + length < n && s.equal(length, s, i + length)) length++;
    z.set(0, i, length);
    if (length > 0 && i + length - 1 > right) {
      left = i;
      right = i + length - 1;
      s.range("box", left, right);
      s.range("prefix", 0, right - left);
    }
  }
  return z;
}

// Every position of the text at which the pattern occurs.
std::vector<int> find_all(const std::string& text, const std::string& pattern, Tracer& t) {
  int m = static_cast<int>(pattern.size());
  TracedText s = t.text("string", pattern + SEPARATOR + text);
  TracedGrid z = z_array(s, t);
  std::vector<int> found;
  for (int i = m + 1; i < s.size(); i++) {
    if (z.value(0, i) == m) {  // the whole pattern is repeated here
      found.push_back(i - m - 1);
      for (int k = i; k < i + m; k++) s.mark(k, "done");
      t.set("matches", joined(found));
    }
  }
  return found;
}

void run(const Json& input, Tracer& t) {
  if (input.contains("pattern")) {
    std::vector<int> found = find_all(input["text"].as_string(), input["pattern"].as_string(), t);
    if (found.empty()) t.note("The pattern does not occur in the text");
  } else {
    TracedText s = t.text("string", input["text"].as_string());
    z_array(s, t);
  }
}

ALGOVIZ_TOPIC("strings/z-algorithm", run)

}  // namespace
