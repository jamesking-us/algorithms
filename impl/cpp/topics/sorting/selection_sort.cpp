// Selection sort: repeatedly move the smallest remaining value to the front.
#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

void selection_sort(TracedArray& a) {
  int n = a.size();
  for (int i = 0; i < n - 1; ++i) {
    int smallest = i;
    a.pointer("smallest", smallest);
    for (int j = i + 1; j < n; ++j) {
      if (a.less(j, smallest)) {
        smallest = j;
        a.pointer("smallest", smallest);
      }
    }
    a.swap(i, smallest);
    a.mark(i, "done");
  }
  a.pointer("smallest", -1);
  if (n > 0) {
    a.mark(n - 1, "done");  // the one value left is the largest
  }
}

void run(const Json& input, Tracer& t) {
  TracedArray a = t.array("a", input["values"]);
  selection_sort(a);
}

ALGOVIZ_TOPIC("sorting/selection-sort", run)

}  // namespace
