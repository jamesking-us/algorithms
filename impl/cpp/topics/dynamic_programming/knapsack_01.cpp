// 0/1 knapsack: the most valuable set of items that fits, where each item is taken or left.
#include <algorithm>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// Return the indices of a most valuable set of items whose total weight fits in capacity.
std::vector<int> knapsack(const std::vector<int>& weights, const std::vector<int>& values, int capacity, Tracer& t) {
  const int n = static_cast<int>(weights.size());
  std::vector<std::string> row_labels{"none"};
  for (int k = 0; k < n; k++) {
    row_labels.push_back("w" + std::to_string(weights[k]) + " v" + std::to_string(values[k]));
  }
  std::vector<std::string> col_labels;
  for (int c = 0; c <= capacity; c++) {
    col_labels.push_back(std::to_string(c));
  }
  TracedGrid dp = t.table("dp", row_labels, col_labels);
  for (int c = 0; c <= capacity; c++) {
    dp.set(0, c, 0);  // with no items to choose from, the knapsack is worth nothing
  }

  for (int i = 1; i <= n; i++) {
    const int weight = weights[i - 1];
    const int value = values[i - 1];
    for (int c = 0; c <= capacity; c++) {
      int skip = dp.get(i - 1, c);
      if (weight > c) {
        dp.set(i, c, skip);  // the item does not fit
      } else {
        int rest = dp.get(i - 1, c - weight);
        dp.set(i, c, std::max(skip, rest + value));
      }
    }
  }
  t.set("best value", dp.value(n, capacity));

  // Walk back from the corner: a value that differs from the one above means the item was taken.
  std::vector<int> taken;
  int c = capacity;
  for (int i = n; i > 0; i--) {
    if (dp.value(i, c) != dp.value(i - 1, c)) {
      dp.mark(i, c, "path");
      taken.push_back(i - 1);
      c -= weights[i - 1];
    } else {
      dp.mark(i, c, "visited");
    }
  }
  std::reverse(taken.begin(), taken.end());
  return taken;
}

void run(const Json& input, Tracer& t) {
  knapsack(input["weights"].as_int_vector(), input["values"].as_int_vector(),
           static_cast<int>(input["capacity"].as_int()), t);
}

ALGOVIZ_TOPIC("dynamic-programming/knapsack-01", run)

}  // namespace
