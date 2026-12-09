// Suffix array: the suffixes of a text in sorted order, built by prefix doubling, with Kasai's LCP array and a search.
#include <algorithm>
#include <numeric>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

const int kRank = 0, kNext = 1;  // the rows of the table of keys: one column for each position of the text
const int kSa = 0, kLcp = 1;  // the rows of the table of sorted suffixes: one column for each place in the order

struct Tables {
  TracedGrid keys;
  TracedGrid order;
};

// One column label per character.
std::vector<std::string> characters(const std::string& s) {
  std::vector<std::string> out;
  for (char ch : s) out.emplace_back(1, ch);
  return out;
}

// Sort the suffixes of a non-empty text by prefix doubling.
//
// Returns two tables. Row `sa` of the second lists the starting positions of the suffixes
// in sorted order; row `rank` of the first ends as its inverse, the place of every suffix
// in that order.
Tables suffix_array(TracedText& text, Tracer& t) {
  int n = text.size();
  std::string s = text.str();
  std::vector<std::string> places;
  for (int j = 0; j < n; j++) places.push_back(std::to_string(j));
  TracedGrid keys = t.table("keys", {"rank", "next"}, characters(s));
  TracedGrid order = t.table("sorted", {"sa", "lcp"}, places);

  // To begin with, a suffix is ranked by its first character alone.
  t.note("Rank every suffix by its first character");
  std::string letters = s;
  std::sort(letters.begin(), letters.end());
  letters.erase(std::unique(letters.begin(), letters.end()), letters.end());
  for (int i = 0; i < n; i++) {
    keys.set(kRank, i, static_cast<int>(letters.find(s[i])));
  }

  auto pair = [&keys](int i) { return std::make_pair(keys.value(kRank, i), keys.value(kNext, i)); };

  std::vector<bool> settled(n, false);  // by place in the order: is the suffix there in its final place?
  int k = 1;  // the ranks say how the suffixes compare on their first k characters
  while (true) {
    // The first 2k characters of a suffix are its first k, then the first k of the suffix
    // k places on. A suffix that ends before that gets -1, which sorts before every rank.
    t.note("Sort by the first " + std::to_string(2 * k) + " characters: pair each rank with the rank " +
           std::to_string(k) + " to its right");
    for (int i = 0; i < n; i++) {
      keys.set(kNext, i, i + k < n ? keys.value(kRank, i + k) : -1);
    }
    std::vector<int> by_pair(n);
    std::iota(by_pair.begin(), by_pair.end(), 0);
    std::sort(by_pair.begin(), by_pair.end(), [&pair](int a, int b) {
      return std::make_pair(pair(a), a) < std::make_pair(pair(b), b);
    });
    for (int j = 0; j < n; j++) {
      order.set(kSa, j, by_pair[j]);
    }

    // Number the pairs in sorted order. Equal pairs are equal first 2k characters: one rank.
    std::vector<int> ranks(n, 0);  // by place in the order
    for (int j = 1; j < n; j++) {
      ranks[j] = pair(by_pair[j]) == pair(by_pair[j - 1]) ? ranks[j - 1] : ranks[j - 1] + 1;
    }
    for (int j = 0; j < n; j++) {
      keys.set(kRank, by_pair[j], ranks[j]);
      bool alone = (j == 0 || ranks[j - 1] != ranks[j]) && (j == n - 1 || ranks[j + 1] != ranks[j]);
      if (alone && !settled[j]) {
        order.mark(kSa, j, "done");  // no other suffix shares its rank: it will not move again
        settled[j] = true;
      }
    }
    if (ranks[n - 1] == n - 1) break;  // every suffix has a rank of its own: the order is final
    k *= 2;
  }
  return {keys, order};
}

// Kasai's algorithm: fill row `lcp`.
//
// Entry j is the number of leading characters that the suffix in place j shares with the
// suffix in place j - 1, its neighbour in sorted order.
void lcp_array(TracedText& text, TracedGrid& keys, TracedGrid& order) {
  int n = text.size();
  order.set(kLcp, 0, 0);  // the first suffix has none before it
  int shared = 0;
  for (int i = 0; i < n; i++) {  // the suffixes in the order of the text: each is the one before with a character removed
    int j = keys.get(kRank, i);
    if (j == 0) {
      shared = 0;
      continue;
    }
    int neighbour = order.get(kSa, j - 1);
    text.range("suffix", i, n - 1);
    text.range("neighbour", neighbour, n - 1);
    while (i + shared < n && neighbour + shared < n && text.equal(i + shared, text, neighbour + shared)) {
      shared++;
    }
    order.set(kLcp, j, shared);
    if (shared > 0) shared--;  // the next suffix keeps all but the first of these characters
  }
  text.range("suffix", 0, -1);
  text.range("neighbour", 0, -1);
}

// The longest substring that occurs at least twice: the largest entry of row `lcp`.
std::string longest_repeat(TracedText& text, TracedGrid& order, Tracer& t) {
  int best = 0;
  for (int j = 1; j < text.size(); j++) {
    if (order.value(kLcp, j) > order.value(kLcp, best)) best = j;
  }
  int length = order.value(kLcp, best);
  if (length == 0) {
    t.note("Every entry of lcp is 0: no character occurs twice");
    return "";
  }
  int start = order.value(kSa, best);
  order.mark(kLcp, best, "path");
  text.range("repeat", start, start + length - 1);
  std::string repeat = text.str().substr(start, length);
  t.note("The largest entry of lcp is " + std::to_string(length) + ": \"" + repeat +
         "\" is the longest substring that occurs twice");
  return repeat;
}

// Compare the suffix that starts at `start` with the pattern.
//
// Returns -1 if the suffix sorts before the pattern, 0 if it begins with the pattern,
// and 1 if it sorts after it.
int compare(TracedText& text, int start, TracedText& pattern) {
  pattern.align(text, start);
  for (int c = 0; c < pattern.size(); c++) {
    if (start + c == text.size()) {
      return -1;  // the suffix ran out first: a string sorts before any longer string it begins
    }
    if (!text.equal(start + c, pattern, c)) {
      return text.peek(start + c) < pattern.peek(c) ? -1 : 1;
    }
  }
  return 0;
}

// Every position at which the non-empty pattern occurs in the text, in increasing order.
std::vector<int> find_all(TracedText& text, TracedText& pattern, TracedGrid& order, Tracer& t) {
  int n = text.size();
  int m = pattern.size();
  // Binary search for the first suffix that does not sort before the pattern: its place is in lo..hi.
  int lo = 0, hi = n;
  bool begins = false;  // does the suffix in place hi begin with the pattern?
  t.set("lo", lo);
  t.set("hi", hi);
  while (lo < hi) {
    int mid = (lo + hi) / 2;
    int start = order.get(kSa, mid);
    int verdict = compare(text, start, pattern);
    if (verdict < 0) {
      lo = mid + 1;
      t.set("lo", lo);
    } else {
      hi = mid;
      begins = verdict == 0;
      t.set("hi", hi);
    }
  }

  // The suffixes that begin with the pattern stand together in the order, and lcp says where they stop.
  std::vector<int> found;
  if (begins) {
    int j = lo;
    found.push_back(order.value(kSa, j));
    order.mark(kSa, j, "path");
    j++;
    while (j < n && order.get(kLcp, j) >= m) {
      found.push_back(order.value(kSa, j));
      order.mark(kSa, j, "path");
      j++;
    }
  }
  std::sort(found.begin(), found.end());
  return found;
}

std::string joined(const std::vector<int>& positions) {
  std::string out;
  for (int position : positions) {
    if (!out.empty()) out += ", ";
    out += std::to_string(position);
  }
  return out;
}

void run(const Json& input, Tracer& t) {
  TracedText text = t.text("text", input["text"].as_string());
  std::optional<TracedText> pattern;
  if (input.contains("pattern")) pattern = t.text("pattern", input["pattern"].as_string());
  Tables tables = suffix_array(text, t);
  lcp_array(text, tables.keys, tables.order);
  if (pattern) {
    std::vector<int> found = find_all(text, *pattern, tables.order, t);
    if (!found.empty()) {
      t.set("matches", joined(found));
    } else {
      t.note("The pattern does not occur in the text");
    }
  } else {
    longest_repeat(text, tables.order, t);
  }
}

ALGOVIZ_TOPIC("strings/suffix-array", run)

}  // namespace
