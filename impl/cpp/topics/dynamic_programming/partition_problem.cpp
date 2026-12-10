// Partition problem: split the numbers into two groups with equal sums, by subset sum to half the total.
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// Put every value in `first` or `second` so that both add up to the same. Return false if that cannot be done.
bool partition(TracedArray& values, TracedList& first, TracedList& second, Tracer& t) {
  const int n = values.size();
  int total = 0;
  for (int i = 0; i < n; i++) {
    total += values.get(i);
  }
  t.set("total", total);
  if (total % 2 == 1) {
    t.note("The total " + std::to_string(total) + " is odd: no two groups of whole numbers can have equal sums");
    return false;
  }
  const int half = total / 2;
  t.set("half", half);

  // reach[i][s] is 1 if some of the first i values add up to exactly s.
  std::vector<std::string> row_labels = {"none"};
  std::vector<std::string> col_labels;
  for (int i = 0; i < n; i++) row_labels.push_back(std::to_string(values.peek(i)));
  for (int s = 0; s <= half; s++) col_labels.push_back(std::to_string(s));
  TracedGrid reach = t.table("reach", row_labels, col_labels);
  reach.set(0, 0, 1);  // no values add up to 0
  for (int s = 1; s <= half; s++) {
    reach.set(0, s, 0);
  }
  for (int i = 1; i <= n; i++) {
    const int value = values.peek(i - 1);
    values.pointer("i", i - 1);
    for (int s = 0; s <= half; s++) {
      int reachable = reach.get(i - 1, s);  // leave the value out
      if (reachable == 0 && value <= s) {
        reachable = reach.get(i - 1, s - value);  // put the value in
      }
      reach.set(i, s, reachable);
    }
  }
  values.pointer("i", -1);

  if (reach.value(n, half) == 0) {
    t.note("No group of the values adds up to " + std::to_string(half));
    return false;
  }

  // Walk back from the corner. Where the cell above also holds 1, the value was not needed.
  int s = half;
  for (int i = n; i > 0; i--) {
    if (reach.value(i - 1, s) == 1) {
      reach.mark(i, s, "visited");
      values.mark(i - 1, "visited");
      second.append(values.peek(i - 1));
    } else {
      reach.mark(i, s, "path");
      values.mark(i - 1, "path");
      first.append(values.peek(i - 1));
      s -= values.peek(i - 1);
    }
  }
  return true;
}

void run(const Json& input, Tracer& t) {
  TracedArray values = t.array("values", input["values"]);
  TracedList first = t.list("first group");
  TracedList second = t.list("second group");
  partition(values, first, second, t);
}

ALGOVIZ_TOPIC("dynamic-programming/partition-problem", run)

}  // namespace
