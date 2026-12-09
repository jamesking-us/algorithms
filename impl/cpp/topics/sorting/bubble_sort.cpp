// Bubble sort, stopping early when a pass makes no swap.
#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

void bubble_sort(TracedArray& a) {
  int end = a.size() - 1;  // everything after `end` is in its final position
  bool swapped = true;
  while (end > 0 && swapped) {
    swapped = false;
    for (int j = 0; j < end; ++j) {
      if (a.less(j + 1, j)) {
        a.swap(j, j + 1);
        swapped = true;
      }
    }
    a.mark(end, "done");
    --end;
  }
  for (int i = end; i >= 0; --i) {  // no swap in the last pass: the rest is in order too
    a.mark(i, "done");
  }
}

void run(const Json& input, Tracer& t) {
  TracedArray a = t.array("a", input["values"]);
  bubble_sort(a);
}

ALGOVIZ_TOPIC("sorting/bubble-sort", run)

}  // namespace
