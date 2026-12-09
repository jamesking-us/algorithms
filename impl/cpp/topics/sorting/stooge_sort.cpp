// Stooge sort: sort the first two thirds, then the last two thirds, then the first two thirds again.
#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// Sort a[lo..hi].
void sort(TracedArray& a, Tracer& t, int lo, int hi) {
  t.enter("sort", {{"lo", lo}, {"hi", hi}});
  a.range("part", lo, hi);
  if (a.less(hi, lo)) {
    a.swap(lo, hi);
  }
  if (hi - lo + 1 > 2) {
    int third = (hi - lo + 1) / 3;
    sort(a, t, lo, hi - third);  // first two thirds
    sort(a, t, lo + third, hi);  // last two thirds: the largest third is now in place
    sort(a, t, lo, hi - third);  // first two thirds again
  }
  t.exit();
}

void stooge_sort(TracedArray& a, Tracer& t) {
  if (a.size() > 0) {
    sort(a, t, 0, a.size() - 1);
  }
  a.range("part", 0, -1);
  for (int i = 0; i < a.size(); ++i) {
    a.mark(i, "done");
  }
}

void run(const Json& input, Tracer& t) {
  TracedArray a = t.array("a", input["values"]);
  stooge_sort(a, t);
}

ALGOVIZ_TOPIC("sorting/stooge-sort", run)

}  // namespace
