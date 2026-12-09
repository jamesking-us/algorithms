// Subset sum: can some of the numbers be chosen so that they add up to the target?
#include <algorithm>
#include <optional>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// Return the indices of values that add up to target, or nothing if no subset does.
std::optional<std::vector<int>> subset_sum(const std::vector<int>& values, int target, Tracer& t) {
  const int n = static_cast<int>(values.size());
  std::vector<std::string> row_labels{"none"};
  for (int v : values) {
    row_labels.push_back(std::to_string(v));
  }
  std::vector<std::string> col_labels;
  for (int s = 0; s <= target; s++) {
    col_labels.push_back(std::to_string(s));
  }
  TracedGrid dp = t.table("dp", row_labels, col_labels);
  dp.set(0, 0, 1);  // choosing nothing adds up to 0
  for (int s = 1; s <= target; s++) {
    dp.set(0, s, 0);
  }

  for (int i = 1; i <= n; i++) {
    const int value = values[i - 1];
    for (int s = 0; s <= target; s++) {
      int reachable = dp.get(i - 1, s);  // without this number
      if (reachable == 0 && value <= s) {
        reachable = dp.get(i - 1, s - value);  // with this number
      }
      dp.set(i, s, reachable);
    }
  }

  if (dp.value(n, target) == 0) {
    t.note("No subset adds up to the target");
    return std::nullopt;
  }

  // Walk back from the corner: a number is needed only where the cell above holds 0.
  std::vector<int> chosen;
  int s = target;
  for (int i = n; i > 0; i--) {
    if (dp.value(i - 1, s) == 1) {
      dp.mark(i, s, "visited");
    } else {
      dp.mark(i, s, "path");
      chosen.push_back(i - 1);
      s -= values[i - 1];
    }
  }
  std::reverse(chosen.begin(), chosen.end());
  return chosen;
}

void run(const Json& input, Tracer& t) {
  subset_sum(input["values"].as_int_vector(), static_cast<int>(input["target"].as_int()), t);
}

ALGOVIZ_TOPIC("dynamic-programming/subset-sum", run)

}  // namespace
