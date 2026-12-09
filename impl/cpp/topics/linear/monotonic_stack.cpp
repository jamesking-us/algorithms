// Monotonic stack: a stack whose values stay in order from bottom to top. One pass with it finds,
// for every position, the next greater value to its right, or the largest rectangle under a histogram.
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// Write into `answer` the first value to the right of each position that is greater than it,
// or -1 if there is none.
//
// The stack holds the positions still waiting for their answer. Their values never increase from
// the bottom to the top, so a new value that beats the top has found the answer for it, and may
// go on to beat the positions below it too.
void next_greater(TracedArray& values, TracedArray& answer, TracedStack& stack) {
  for (int i = 0; i < values.size(); i++) {
    values.pointer("i", i);
    while (!stack.empty() && values.less(stack.top(), i)) {
      int j = stack.pop();
      int value = values.get(i);
      answer.set(j, value);
      values.mark(j, "done");
    }
    stack.push(i);
    values.mark(i, "frontier");
  }
  values.pointer("i", -1);
  // Whatever is left on the stack has nothing greater to its right: its answer stays -1.
  while (!stack.empty()) {
    int j = stack.pop();
    values.mark(j, "rejected");
  }
}

// The largest area of a rectangle that fits under the bars of a histogram, each one unit wide.
//
// The stack holds positions whose heights never decrease from the bottom to the top. When a
// lower bar arrives at i, each taller bar popped is the shortest bar of a rectangle that spans
// from just after the bar below it on the stack to just before i: that is as far as it reaches.
int largest_rectangle(TracedArray& heights, TracedStack& stack, Tracer& t) {
  int n = heights.size();
  int best = 0;
  int best_lo = 0;
  int best_hi = -1;
  for (int i = 0; i <= n; i++) {
    heights.pointer("i", i < n ? i : -1);
    // Past the last bar comes an imaginary bar of height 0, lower than all of them.
    while (!stack.empty() && (i == n || heights.less(i, stack.top()))) {
      int top = stack.pop();
      int height = heights.get(top);
      int left = stack.empty() ? 0 : stack.top() + 1;
      int area = height * (i - left);
      heights.mark(top, "done");
      heights.range("rectangle", left, i - 1);
      t.set("area", std::to_string(height) + " x " + std::to_string(i - left) + " = " + std::to_string(area));
      if (area > best) {
        best = area;
        best_lo = left;
        best_hi = i - 1;
        t.set("best", best);
      }
    }
    if (i < n) {
      stack.push(i);
      heights.mark(i, "frontier");
    }
  }
  heights.range("rectangle", best_lo, best_hi);
  t.set("area", Json());
  return best;
}

void run(const Json& input, Tracer& t) {
  std::vector<int> values = input["values"].as_int_vector();
  if (input["problem"].as_string() == "histogram") {
    t.legend("frontier", "On the stack");
    t.legend("done", "Measured");
    TracedArray heights = t.array("heights", values);
    TracedStack stack = t.stack("stack");
    t.set("best", 0);
    int best = largest_rectangle(heights, stack, t);
    t.note("The largest rectangle has area " + std::to_string(best));
  } else {
    t.legend("frontier", "Waiting");
    t.legend("done", "Answered");
    t.legend("rejected", "Nothing greater");
    TracedArray array = t.array("values", values);
    TracedArray answer = t.array("next greater", std::vector<int>(values.size(), -1));
    TracedStack stack = t.stack("stack");
    next_greater(array, answer, stack);
  }
}

ALGOVIZ_TOPIC("linear/monotonic-stack", run)

}  // namespace
