// Monotonic stack: a stack whose values stay in order from bottom to top. One pass with it finds,
// for every position, the next greater value to its right, or the largest rectangle under a histogram.
#include "algoviz/topic.h"

// Write into `answer` the first value to the right of each position that is greater than it,
// or -1 if there is none.
//
// The stack holds the positions still waiting for their answer. Their values never increase from
// the bottom to the top, so a new value that beats the top has found the answer for it, and may
// go on to beat the positions below it too.
static void next_greater(AvArray *values, AvArray *answer, AvStack *stack) {
  for (int i = 0; i < av_array_size(values); i++) {
    av_array_pointer(values, "i", i);
    while (!av_stack_empty(stack) && av_array_less(values, av_stack_top(stack), i)) {
      int j = av_stack_pop(stack);
      int value = av_array_get(values, i);
      av_array_set(answer, j, value);
      av_array_mark(values, j, "done");
    }
    av_stack_push(stack, i);
    av_array_mark(values, i, "frontier");
  }
  av_array_pointer(values, "i", -1);
  // Whatever is left on the stack has nothing greater to its right: its answer stays -1.
  while (!av_stack_empty(stack)) {
    int j = av_stack_pop(stack);
    av_array_mark(values, j, "rejected");
  }
}

// The largest area of a rectangle that fits under the bars of a histogram, each one unit wide.
//
// The stack holds positions whose heights never decrease from the bottom to the top. When a
// lower bar arrives at i, each taller bar popped is the shortest bar of a rectangle that spans
// from just after the bar below it on the stack to just before i: that is as far as it reaches.
static long long largest_rectangle(AvArray *heights, AvStack *stack, AvTracer *t) {
  int n = av_array_size(heights);
  long long best = 0;
  int best_lo = 0;
  int best_hi = -1;
  for (int i = 0; i <= n; i++) {
    av_array_pointer(heights, "i", i < n ? i : -1);
    // Past the last bar comes an imaginary bar of height 0, lower than all of them.
    while (!av_stack_empty(stack) && (i == n || av_array_less(heights, i, av_stack_top(stack)))) {
      int top = av_stack_pop(stack);
      int height = av_array_get(heights, top);
      int left = av_stack_empty(stack) ? 0 : av_stack_top(stack) + 1;
      long long area = (long long)height * (i - left);
      av_array_mark(heights, top, "done");
      av_array_range(heights, "rectangle", left, i - 1);
      av_set(t, "area", av_str(av_format("%d x %d = %lld", height, i - left, area)));
      if (area > best) {
        best = area;
        best_lo = left;
        best_hi = i - 1;
        av_set(t, "best", av_int(best));
      }
    }
    if (i < n) {
      av_stack_push(stack, i);
      av_array_mark(heights, i, "frontier");
    }
  }
  av_array_range(heights, "rectangle", best_lo, best_hi);
  av_set(t, "area", av_null());
  return best;
}

static void run(const AvJson *input, AvTracer *t) {
  const AvJson *json = av_get(input, "values");
  const int *values = av_as_ints(json);
  int n = av_len(json);
  if (strcmp(av_get_str(input, "problem"), "histogram") == 0) {
    av_legend(t, "frontier", "On the stack");
    av_legend(t, "done", "Measured");
    AvArray *heights = av_array(t, "heights", values, n);
    AvStack *stack = av_stack(t, "stack", NULL);
    av_set(t, "best", av_int(0));
    long long best = largest_rectangle(heights, stack, t);
    av_notef(t, "The largest rectangle has area %lld", best);
  } else {
    av_legend(t, "frontier", "Waiting");
    av_legend(t, "done", "Answered");
    av_legend(t, "rejected", "Nothing greater");
    AvArray *array = av_array(t, "values", values, n);
    int *none = AV_NEW(int, n);
    for (int i = 0; i < n; i++) none[i] = -1;
    AvArray *answer = av_array(t, "next greater", none, n);
    AvStack *stack = av_stack(t, "stack", NULL);
    next_greater(array, answer, stack);
  }
}

ALGOVIZ_TOPIC("linear/monotonic-stack", run);
