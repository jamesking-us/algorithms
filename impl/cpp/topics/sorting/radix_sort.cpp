// LSD radix sort in base 10: a stable counting sort on each digit, least significant first.
#include <algorithm>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

const int BASE = 10;

// Reorder a by one decimal digit, keeping values with the same digit in their current order.
void sort_by_digit(TracedArray& a, TracedArray& count, TracedArray& output, int place) {
  int n = a.size();
  for (int i = 0; i < n; ++i) {  // count how many values have each digit
    int d = a.get(i) / place % BASE;
    count.set(d, count.get(d) + 1);
  }
  int start = 0;
  for (int d = 0; d < BASE; ++d) {  // turn each count into the position where that digit's block starts
    int occurrences = count.get(d);
    count.set(d, start);
    start += occurrences;
  }
  for (int i = 0; i < n; ++i) {  // place each value at the next free position of its digit's block
    int v = a.get(i);
    int d = v / place % BASE;
    int position = count.get(d);
    output.set(position, v);
    output.mark(position, "visited");
    count.set(d, position + 1);
  }
  for (int i = 0; i < n; ++i) {  // copy back
    a.set(i, output.get(i));
    output.mark(i, "idle");
  }
  for (int d = 0; d < BASE; ++d) {  // clear the counts for the next digit
    count.set(d, 0);
  }
}

// Sort a, whose values must all be integers in 0..largest.
void radix_sort(TracedArray& a, Tracer& t, int largest) {
  TracedArray count = t.array("count", Json(std::vector<int>(BASE, 0)));
  TracedArray output = t.array("output", Json(std::vector<int>(a.size(), 0)));
  int place = 1;  // 1 selects the ones digit, 10 the tens, 100 the hundreds, ...
  while (place <= largest) {
    t.set("place", place);
    sort_by_digit(a, count, output, place);
    place *= BASE;
  }
  for (int i = 0; i < a.size(); ++i) {
    a.mark(i, "done");
  }
}

void run(const Json& input, Tracer& t) {
  std::vector<int> values = input["values"].as_int_vector();
  int largest = values.empty() ? 0 : *std::max_element(values.begin(), values.end());
  TracedArray a = t.array("a", input["values"]);
  radix_sort(a, t, largest);
}

ALGOVIZ_TOPIC("sorting/radix-sort", run)

}  // namespace
