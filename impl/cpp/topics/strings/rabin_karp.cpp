// Rabin-Karp: compare one number per position, a rolling hash, and characters only when the numbers agree.
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

const int BASE = 256;  // a string is read as a number with one base-256 digit per character
const int MODULUS = 101;  // a small prime: the hashes stay readable, and now and then two strings share one

std::string joined(const std::vector<int>& positions) {
  std::string out;
  for (int position : positions) {
    if (!out.empty()) out += ", ";
    out += std::to_string(position);
  }
  return out;
}

// The first `length` characters, read as a number in base BASE, modulo MODULUS.
int hash_of(TracedText& s, int length) {
  int value = 0;
  for (int k = 0; k < length; k++) {
    value = (value * BASE + static_cast<unsigned char>(s.get(k))) % MODULUS;
  }
  return value;
}

// Every position of the text at which the pattern occurs.
std::vector<int> find_all(TracedText& text, TracedText& pattern, Tracer& t) {
  int n = text.size();
  int m = pattern.size();
  std::vector<int> found;
  if (m > n) return found;
  int high = 1;  // the weight of a window's first character: BASE^(m-1) mod MODULUS
  for (int k = 0; k < m - 1; k++) high = high * BASE % MODULUS;
  int target = hash_of(pattern, m);
  t.set("pattern hash", target);
  int window = hash_of(text, m);
  int spurious = 0;
  for (int start = 0; start + m <= n; start++) {
    text.range("window", start, start + m - 1);
    t.set("window hash", window);
    if (window == target) {
      // Equal hashes only say that the strings may be equal: compare them.
      pattern.align(text, start);
      int matched = 0;
      while (matched < m && text.equal(start + matched, pattern, matched)) matched++;
      if (matched == m) {
        found.push_back(start);
        for (int i = start; i < start + m; i++) text.mark(i, "done");
        t.set("matches", joined(found));
      } else {
        spurious++;
        t.set("spurious hits", spurious);
      }
    }
    if (start + m < n) {
      // Roll the hash: take out the character that leaves the window, bring in the next one.
      int leaving = static_cast<unsigned char>(text.get(start));
      int entering = static_cast<unsigned char>(text.get(start + m));
      window = (window + MODULUS - leaving * high % MODULUS) % MODULUS;
      window = (window * BASE + entering) % MODULUS;
    }
  }
  return found;
}

void run(const Json& input, Tracer& t) {
  TracedText text = t.text("text", input["text"].as_string());
  TracedText pattern = t.text("pattern", input["pattern"].as_string());
  std::vector<int> found = find_all(text, pattern, t);
  if (found.empty()) t.note("The pattern does not occur in the text");
}

ALGOVIZ_TOPIC("strings/rabin-karp", run)

}  // namespace
