// Linear search: look at every element in turn until the target turns up.
#include "algoviz/topic.h"

// Return the index of the first element equal to target, or -1 if there is none.
static int linear_search(AvArray *a, AvTracer *t, int target) {
  av_set(t, "target", av_int(target));
  for (int i = 0; i < av_array_size(a); i++) {
    av_array_pointer(a, "i", i);
    if (av_array_get(a, i) == target) {
      av_array_mark(a, i, "path");
      return i;
    }
    av_array_mark(a, i, "rejected");
  }
  av_array_pointer(a, "i", -1);
  av_note(t, "Every element was checked: the target is not in the array");
  return -1;
}

static void run(const AvJson *input, AvTracer *t) {
  AvArray *a = av_array_json(t, "a", av_get(input, "values"));
  linear_search(a, t, (int)av_get_int(input, "target"));
}

ALGOVIZ_TOPIC("searching/linear-search", run);
