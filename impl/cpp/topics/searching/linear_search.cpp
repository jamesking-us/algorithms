// Linear search: look at every element in turn until the target turns up.
#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// Return the index of the first element equal to target, or -1 if there is none.
int linear_search(TracedArray& a, Tracer& t, int target) {
  t.set("target", target);
  for (int i = 0; i < a.size(); ++i) {
    a.pointer("i", i);
    if (a.get(i) == target) {
      a.mark(i, "path");
      return i;
    }
    a.mark(i, "rejected");
  }
  a.pointer("i", -1);
  t.note("Every element was checked: the target is not in the array");
  return -1;
}

void run(const Json& input, Tracer& t) {
  TracedArray a = t.array("a", input["values"]);
  linear_search(a, t, static_cast<int>(input["target"].as_int()));
}

ALGOVIZ_TOPIC("searching/linear-search", run)

}  // namespace
