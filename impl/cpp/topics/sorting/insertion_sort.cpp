// Insertion sort: grow a sorted prefix by sinking each new value into place.
#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

void insertion_sort(TracedArray& a) {
  int n = a.size();
  for (int i = 1; i < n; ++i) {
    a.range("prefix", 0, i);  // a[0..i-1] is sorted; a[i] joins it
    for (int j = i; j > 0 && a.less(j, j - 1); --j) {
      a.swap(j - 1, j);
    }
  }
  a.range("prefix", 0, -1);
  for (int i = 0; i < n; ++i) {
    a.mark(i, "done");
  }
}

void run(const Json& input, Tracer& t) {
  TracedArray a = t.array("a", input["values"]);
  insertion_sort(a);
}

ALGOVIZ_TOPIC("sorting/insertion-sort", run)

}  // namespace
