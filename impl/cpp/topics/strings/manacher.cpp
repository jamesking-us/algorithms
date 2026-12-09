// Manacher: the longest palindromic substring in linear time, by reusing the palindromes already found.
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

const char SEPARATOR = '#';  // any character will do: separators are only ever compared with separators

// One column label per character.
std::vector<std::string> characters(const std::string& s) {
  std::vector<std::string> out;
  for (char ch : s) out.emplace_back(1, ch);
  return out;
}

// The longest substring of the text that reads the same in both directions; the first, if several.
//
// The work is done on the text with a separator before, between and after its characters:
// ABBA becomes #A#B#B#A#. There every palindrome has odd length and a single centre, on a
// letter or on a separator, and its radius is the length of the palindrome in the text.
std::string longest_palindrome(const std::string& text, Tracer& t) {
  std::string padded(1, SEPARATOR);
  for (char ch : text) {
    padded += ch;
    padded += SEPARATOR;
  }
  TracedText s = t.text("text", padded);
  int n = s.size();
  TracedGrid radius = t.table("radius", {"radius"}, characters(s.str()));
  int centre = 0;  // of the palindromes found so far, the one that reaches furthest right
  int right = 0;  // is s[2 * centre - right .. right]
  int best = 0;  // the centre with the largest radius
  for (int i = 0; i < n; i++) {
    s.pointer("i", i);
    int r = 0;
    if (i < right) {
      // Inside that palindrome, i is the mirror image of 2 * centre - i.
      int mirrored = radius.get(0, 2 * centre - i);
      if (mirrored < right - i) {
        radius.set(0, i, mirrored);  // the mirrored palindrome fits inside: nothing to compare
        continue;
      }
      r = right - i;  // it reaches the edge: at least this much, maybe more
    }
    while (i - r - 1 >= 0 && i + r + 1 < n && s.equal(i - r - 1, s, i + r + 1)) r++;
    radius.set(0, i, r);
    if (i + r > right) {
      centre = i;
      right = i + r;
      s.range("palindrome", centre - r, right);
      s.pointer("centre", centre);
    }
    if (r > radius.value(0, best)) best = i;
  }
  int length = radius.value(0, best);
  for (int k = best - length + 1; k < best + length; k += 2) {  // the letters between the separators
    s.mark(k, "path");
  }
  int start = (best - length) / 2;  // back from positions with separators to positions in the text
  std::string answer = text.substr(static_cast<std::size_t>(start), static_cast<std::size_t>(length));
  t.set("longest palindrome", answer);
  return answer;
}

void run(const Json& input, Tracer& t) {
  longest_palindrome(input["text"].as_string(), t);
}

ALGOVIZ_TOPIC("strings/manacher", run)

}  // namespace
