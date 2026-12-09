// Shellsort with Knuth's gap sequence (..., 40, 13, 4, 1).
#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

void shellsort(TracedArray& a, Tracer& t) {
  int n = a.size();
  int gap = 1;
  while (gap < n / 3) {
    gap = 3 * gap + 1;  // 1, 4, 13, 40, ...
  }
  while (gap >= 1) {
    t.set("gap", gap);
    // Insertion sort, but comparing and swapping values `gap` positions apart.
    for (int i = gap; i < n; ++i) {
      for (int j = i; j >= gap && a.less(j, j - gap); j -= gap) {
        a.swap(j - gap, j);
      }
    }
    gap /= 3;
  }
  for (int i = 0; i < n; ++i) {
    a.mark(i, "done");
  }
}

void run(const Json& input, Tracer& t) {
  TracedArray a = t.array("a", input["values"]);
  shellsort(a, t);
}

ALGOVIZ_TOPIC("sorting/shellsort", run)

}  // namespace
