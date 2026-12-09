// Odd-even transposition sort: phases that compare disjoint neighbouring pairs, alternately starting at 0 and at 1.
#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

void odd_even_sort(TracedArray& a, Tracer& t) {
  int n = a.size();
  int quiet = 0;  // phases in a row without a swap: after two, every neighbouring pair is in order
  for (int phase = 0; phase < n; ++phase) {  // n phases always suffice
    int first = phase % 2;                   // pairs (0,1), (2,3), ... then (1,2), (3,4), ...
    t.set("phase", phase + 1);
    t.set("pairs", first == 0 ? "(0,1), (2,3), ..." : "(1,2), (3,4), ...");
    bool swapped = false;
    // The pairs of one phase share no position, so they could all be compared at the same time.
    for (int i = first; i < n - 1; i += 2) {
      if (a.less(i + 1, i)) {
        a.swap(i, i + 1);
        swapped = true;
      }
    }
    quiet = swapped ? 0 : quiet + 1;
    if (quiet == 2) {
      break;
    }
  }
  for (int i = 0; i < n; ++i) {
    a.mark(i, "done");
  }
}

void run(const Json& input, Tracer& t) {
  TracedArray a = t.array("a", input["values"]);
  odd_even_sort(a, t);
}

ALGOVIZ_TOPIC("sorting/odd-even-sort", run)

}  // namespace
