// Pancake sort: sort using only prefix reversals ("flips"), bringing the largest value to the top and then to the bottom.
#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// Reverse a[0..k], the only move allowed: a spatula under pancake k turns over everything above it.
void flip(TracedArray& a, int k) {
  a.range("flip", 0, k);
  int i = 0;
  int j = k;
  while (i < j) {
    a.swap(i, j);
    ++i;
    --j;
  }
  a.range("flip", 0, -1);
}

void pancake_sort(TracedArray& a, Tracer& t) {
  int flips = 0;
  t.set("flips", flips);
  for (int size = a.size(); size > 1; --size) {  // a[size..] is sorted and final
    a.range("stack", 0, size - 1);
    int largest = 0;
    a.pointer("largest", largest);
    for (int i = 1; i < size; ++i) {
      if (a.less(largest, i)) {
        largest = i;
        a.pointer("largest", largest);
      }
    }
    a.pointer("largest", -1);
    if (largest != size - 1) {
      if (largest != 0) {
        flip(a, largest);  // the largest value to the front...
        ++flips;
        t.set("flips", flips);
      }
      flip(a, size - 1);  // ...and from there to the end of the stack
      ++flips;
      t.set("flips", flips);
    }
    a.mark(size - 1, "done");
  }
  a.range("stack", 0, -1);
  if (a.size() > 0) {
    a.mark(0, "done");
  }
}

void run(const Json& input, Tracer& t) {
  TracedArray a = t.array("a", input["values"]);
  pancake_sort(a, t);
}

ALGOVIZ_TOPIC("sorting/pancake-sort", run)

}  // namespace
