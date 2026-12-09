// Comb sort: bubble sort over values a gap apart, the gap shrinking by a factor of 1.3 until it is 1.
#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

void comb_sort(TracedArray& a, Tracer& t) {
  int n = a.size();
  int gap = n;
  bool done = false;
  while (!done) {
    gap = gap * 10 / 13;  // divide by 1.3, in integers so that every language agrees
    if (gap <= 1) {
      gap = 1;
      done = true;  // with gap 1 this is bubble sort: a pass without a swap ends it
    }
    t.set("gap", gap);
    for (int i = 0; i < n - gap; ++i) {
      if (a.less(i + gap, i)) {
        a.swap(i, i + gap);
        done = false;
      }
    }
  }
  for (int i = 0; i < n; ++i) {
    a.mark(i, "done");
  }
}

void run(const Json& input, Tracer& t) {
  TracedArray a = t.array("a", input["values"]);
  comb_sort(a, t);
}

ALGOVIZ_TOPIC("sorting/comb-sort", run)

}  // namespace
