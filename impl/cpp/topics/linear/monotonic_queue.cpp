// Monotonic queue: a deque of positions whose values decrease from front to back. It gives the
// maximum of every window of k consecutive values in one pass, at a constant cost per value on average.
#include <algorithm>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// Write the maximum of values[s..s+k-1] into maximum[s] for every start s.
//
// The deque holds, in deque[front..back-1], positions inside the window whose values decrease
// from front to back. Each one is the maximum of some window still to come; a value that is beaten
// by a newer one to its right never can be, so it leaves from the back. The front is therefore the
// maximum of the current window, and it leaves once the window has slid past it.
void sliding_maximum(TracedArray& values, int k, TracedArray& deque, TracedArray& maximum) {
  int front = 0;  // deque[front] is the position of the current maximum
  int back = 0;   // one past the last position in the deque
  for (int i = 0; i < values.size(); i++) {
    values.range("window", std::max(0, i - k + 1), i);
    // The window lost position i - k: if that was the front, it goes.
    if (front < back) {
      int first = deque.get(front);
      if (first <= i - k) {
        values.mark(first, "idle");
        front++;
        deque.range("deque", front, back - 1);
      }
    }
    // Values not greater than the new one can never be a maximum again.
    while (front < back) {
      int last = deque.get(back - 1);
      if (values.less(i, last)) {
        break;
      }
      values.mark(last, "rejected");
      back--;
      deque.range("deque", front, back - 1);
    }
    deque.set(back, i);
    back++;
    deque.range("deque", front, back - 1);
    values.mark(i, "frontier");
    if (i >= k - 1) {
      int first = deque.get(front);
      int best = values.get(first);
      maximum.set(i - k + 1, best);
    }
  }
}

void run(const Json& input, Tracer& t) {
  t.legend("frontier", "In the deque");
  t.legend("rejected", "Beaten");
  int k = static_cast<int>(input["k"].as_int());
  std::vector<int> values = input["values"].as_int_vector();
  int n = static_cast<int>(values.size());
  TracedArray array = t.array("values", values);
  TracedArray deque = t.array("deque", std::vector<int>(static_cast<std::size_t>(n), 0));  // each position enters once
  deque.extent(0, n);
  int windows = std::max(0, n - k + 1);
  TracedArray maximum = t.array("maximum", std::vector<int>(static_cast<std::size_t>(windows), 0));
  maximum.extent(0, windows);
  t.set("k", k);
  sliding_maximum(array, k, deque, maximum);
}

ALGOVIZ_TOPIC("linear/monotonic-queue", run)

}  // namespace
