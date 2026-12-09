// Counting sort: sort small non-negative integers without comparing them.
#include <algorithm>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// Sort a, whose values must all be integers in 0..k.
void counting_sort(TracedArray& a, Tracer& t, int k) {
  int n = a.size();
  TracedArray count = t.array("count", Json(std::vector<int>(k + 1, 0)));
  TracedArray output = t.array("output", Json(std::vector<int>(n, 0)));

  t.note("Count how many times each value occurs");
  for (int i = 0; i < n; ++i) {
    int v = a.get(i);
    count.set(v, count.get(v) + 1);
  }

  t.note("Turn each count into the position where that value's block starts");
  int start = 0;
  for (int v = 0; v <= k; ++v) {
    int occurrences = count.get(v);
    count.set(v, start);
    start += occurrences;
  }

  t.note("Place each value at the next free position of its block");
  for (int i = 0; i < n; ++i) {
    int v = a.get(i);
    int position = count.get(v);
    output.set(position, v);
    output.mark(position, "done");
    count.set(v, position + 1);
  }

  t.note("Copy the sorted values back");
  for (int i = 0; i < n; ++i) {
    a.set(i, output.get(i));
    a.mark(i, "done");
  }
}

void run(const Json& input, Tracer& t) {
  std::vector<int> values = input["values"].as_int_vector();
  int largest = values.empty() ? 0 : *std::max_element(values.begin(), values.end());
  TracedArray a = t.array("a", input["values"]);
  counting_sort(a, t, largest);
}

ALGOVIZ_TOPIC("sorting/counting-sort", run)

}  // namespace
