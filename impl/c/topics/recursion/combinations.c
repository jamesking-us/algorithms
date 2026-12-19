// Combinations: every way to choose k of n values, by backtracking, skipping branches that cannot reach k.
#include "algoviz/topic.h"

typedef AV_VEC(AvInts) Results;

// The values in `picked` are chosen. Choose the rest from positions start and later.
static void choose(AvArray *a, AvTracer *t, AvStack *chosen, int k, int start, AvInts *picked, Results *found) {
  const int need = k - picked->len;
  av_enter_with(t, "choose", {"start", av_int(start)}, {"need", av_int(need)});
  if (need == 0) {
    av_push(found, av_ints_copy(picked));  // k values chosen: one combination
    av_set(t, "combinations", av_int(found->len));
    const char *latest = "";
    for (int p = 0; p < picked->len; p++) {
      latest = av_format("%s%s%d", latest, p > 0 ? ", " : "", picked->items[p]);
    }
    av_set(t, "latest", av_str(latest));
    av_exit(t);
    return;
  }
  const int n = av_array_size(a);
  av_array_range(a, "candidates", start, n - 1);
  for (int i = start; i < n; i++) {
    if (n - i < need) {
      // Prune: fewer values are left than are still needed, so no choice from here can succeed.
      av_array_range(a, "too few left", i, n - 1);
      av_array_range(a, "too few left", 0, -1);
      break;
    }
    const int value = av_array_get(a, i);
    av_push(picked, value);
    av_stack_push(chosen, value);
    av_array_mark(a, i, "path");
    choose(a, t, chosen, k, i + 1, picked, found);
    av_array_range(a, "candidates", start, n - 1);
    picked->len--;  // undo the choice, so the next value takes its place
    av_stack_pop(chosen);
    av_array_mark(a, i, "idle");
  }
  av_exit(t);
}

// Return every k-element subset of the values, each in the order the values appear.
static Results combinations(AvArray *a, AvTracer *t, int k) {
  AvStack *chosen = av_stack(t, "chosen", NULL);
  Results found = {0};
  AvInts picked = {0};
  choose(a, t, chosen, k, 0, &picked, &found);
  av_array_range(a, "candidates", 0, -1);
  return found;
}

static void run(const AvJson *input, AvTracer *t) {
  AvArray *a = av_array_json(t, "values", av_get(input, "values"));
  av_legend(t, "path", "Chosen");
  combinations(a, t, (int)av_get_int(input, "k"));
}

ALGOVIZ_TOPIC("recursion/combinations", run);
