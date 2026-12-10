// Kasai's algorithm: the LCP array of a text from its suffix array in O(n), carrying the shared length from one suffix to the next.
#include <algorithm>
#include <numeric>
#include <string>
#include <string_view>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

const int kSa = 0, kLcp = 1;  // the rows of the table of sorted suffixes: one column for each place in the order

// The suffix array, by plain comparison of the suffixes: the input to Kasai's algorithm, not part of it.
std::vector<int> sorted_suffixes(const std::string& s) {
  std::vector<int> order(s.size());
  std::iota(order.begin(), order.end(), 0);
  std::string_view view(s);
  std::sort(order.begin(), order.end(), [view](int a, int b) { return view.substr(a) < view.substr(b); });
  return order;
}

// Fill row `lcp` of `order`: entry k is how many leading characters the suffix in place k
// shares with the suffix in place k - 1, its neighbour in sorted order. Entry 0 is 0.
//
// The suffixes are taken in the order of the text, so that each is the one before with its first
// character removed, and the shared length h carries over less one.
std::vector<int> lcp_array(TracedText& text, TracedGrid& order, TracedGrid& rank, Tracer& t) {
  int n = text.size();
  std::string s = text.str();
  TracedText suffix = t.text("suffix", s);  // the suffix at i, whose first character is cut off as i moves on
  TracedText neighbour = t.text("neighbour", "");  // the suffix just before it in sorted order
  neighbour.align(suffix, 0);
  order.set(kLcp, 0, 0);  // the first suffix has nothing before it
  int h = 0;
  t.set("h", h);
  int shown = 0;  // how many characters the range "first h" covers
  for (int i = 0; i < n; i++) {
    if (i > 0) {
      suffix.remove(0);  // the h - 1 characters still marked are still shared, with the new neighbour too
    }
    text.pointer("i", i);
    int k = rank.get(0, i);
    int j = -1;
    if (k == 0) {
      h = 0;  // the smallest suffix has no neighbour (h is already 0: a larger h would put a suffix before it)
      text.pointer("j", j);
      neighbour.clear();
    } else {
      j = order.get(kSa, k - 1);
      text.pointer("j", j);
      neighbour.splice(0, neighbour.size(), s.substr(static_cast<std::size_t>(j)));
    }
    if (h > 0 || shown > 0) {
      neighbour.range("first h", 0, h - 1);  // known to be shared before any comparison
      shown = h;
    }
    if (k == 0) continue;
    while (i + h < n && j + h < n && suffix.equal(h, neighbour, h)) {
      suffix.mark(h, "done");
      h++;
    }
    order.set(kLcp, k, h);
    if (h > 0) {
      h--;  // the next suffix keeps all but the first of these characters
    }
    t.set("h", h);
  }
  text.pointer("i", -1);
  text.pointer("j", -1);
  if (shown > 0) neighbour.range("first h", 0, -1);
  std::vector<int> lcp;
  for (int k = 0; k < n; k++) lcp.push_back(order.value(kLcp, k));
  return lcp;
}

void run(const Json& input, Tracer& t) {
  t.legend("done", "Shared");
  std::string s = input["text"].as_string();
  int n = static_cast<int>(s.size());
  TracedText text = t.text("text", s);
  std::vector<std::string> places, characters;
  for (int k = 0; k < n; k++) {
    places.push_back(std::to_string(k));
    characters.emplace_back(1, s[static_cast<std::size_t>(k)]);
  }
  TracedGrid order = t.table("sorted", {"sa", "lcp"}, places);
  TracedGrid rank = t.table("rank", {"rank"}, characters);

  // The suffix array is given; its inverse, rank, says where each suffix stands in the order.
  t.note("The suffix array lists the suffixes in sorted order; rank is its inverse");
  std::vector<int> sa = sorted_suffixes(s);
  for (int k = 0; k < n; k++) {
    order.set(kSa, k, sa[static_cast<std::size_t>(k)]);
  }
  for (int k = 0; k < n; k++) {
    int i = order.get(kSa, k);
    rank.set(0, i, k);
  }

  std::vector<int> lcp = lcp_array(text, order, rank, t);

  // Every substring is the beginning of a suffix; lcp[k] of those beginnings were already counted with the suffix before.
  int total = n * (n + 1) / 2;
  int repeated = std::accumulate(lcp.begin(), lcp.end(), 0);
  t.set("distinct substrings", total - repeated);
  t.note(std::to_string(total) + " substrings counted at every place they start, less the " + std::to_string(repeated) +
         " that lcp says the suffix before already began with: " + std::to_string(total - repeated) + " distinct");
}

ALGOVIZ_TOPIC("strings/kasai-lcp-array", run)

}  // namespace
