// Pigeonhole sort: one hole for every value in the range, each value dropped into its own hole, then the holes emptied in order.
#include <algorithm>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

void pigeonhole_sort(TracedArray& a, Tracer& t) {
  int n = a.size();
  if (n == 0) {
    return;
  }
  t.note("Find the smallest and largest values: the range decides how many holes there are");
  int smallest = a.get(0);
  int largest = smallest;
  for (int i = 1; i < n; ++i) {
    int v = a.get(i);
    smallest = std::min(smallest, v);
    largest = std::max(largest, v);
  }
  t.set("min", smallest);
  t.set("max", largest);
  // Hole h is for the value smallest + h, and is headed by that value.
  std::vector<std::string> values;
  for (int h = 0; h <= largest - smallest; h++) values.push_back(std::to_string(smallest + h));
  TracedBuckets holes = t.buckets("holes", largest - smallest + 1, values);

  t.note("Drop each value into its hole");
  for (int i = 0; i < n; ++i) {
    int v = a.get(i);
    int h = v - smallest;
    t.set("hole", h);
    holes.put(h, v);
  }
  t.set("hole", Json());

  t.note("Visit the holes in order and take the values out, first in first out");
  int k = 0;
  for (int h = 0; h < holes.count(); ++h) {
    holes.probe(h);
    while (holes.size(h) > 0) {
      int v = holes.peek_key(h, 0);
      holes.remove(h, 0);
      a.set(k, v);
      a.mark(k, "done");
      ++k;
    }
  }
}

void run(const Json& input, Tracer& t) {
  TracedArray a = t.array("a", input["values"]);
  pigeonhole_sort(a, t);
}

ALGOVIZ_TOPIC("sorting/pigeonhole-sort", run)

}  // namespace
