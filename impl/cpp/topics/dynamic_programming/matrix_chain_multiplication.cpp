// Matrix-chain multiplication: the order of multiplying a chain of matrices that costs least.
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// Mark the subchains that the best order multiplies, and write that order with brackets.
std::string parenthesize(TracedGrid& dp, const std::vector<std::vector<int>>& split,
                         const std::vector<std::string>& names, int i, int j) {
  if (i == j) {
    return names[i];
  }
  dp.mark(i, j, "path");
  const int k = split[i][j];
  std::string left = parenthesize(dp, split, names, i, k);
  std::string right = parenthesize(dp, split, names, k + 1, j);
  return "(" + left + " " + right + ")";
}

// Matrix k (counting from 0) has dims[k] rows and dims[k + 1] columns.
//
// Return the fewest scalar multiplications that multiply the whole chain, and an order
// that achieves it, written with brackets.
std::pair<int, std::string> matrix_chain(const std::vector<int>& dims, Tracer& t) {
  const int n = static_cast<int>(dims.size()) - 1;
  std::vector<std::string> names;
  std::vector<std::string> row_labels;
  for (int k = 0; k < n; k++) {
    names.emplace_back(1, static_cast<char>('A' + k));  // the matrices are called A, B, C, ...
    row_labels.push_back(names[k] + " " + std::to_string(dims[k]) + "x" + std::to_string(dims[k + 1]));
  }
  TracedGrid dp = t.table("dp", row_labels, names);  // dp[i][j]: the cheapest way to multiply matrices i..j
  // Where that cheapest way makes its last multiplication.
  std::vector<std::vector<int>> split(n, std::vector<int>(n, 0));
  for (int i = 0; i < n; i++) {
    dp.set(i, i, 0);  // a single matrix needs no multiplication
  }

  for (int length = 2; length <= n; length++) {
    t.set("chain length", length);
    for (int i = 0; i + length <= n; i++) {
      const int j = i + length - 1;
      int best = -1;
      for (int k = i; k < j; k++) {
        int left = dp.get(i, k);
        int right = dp.get(k + 1, j);
        int cost = left + right + dims[i] * dims[k + 1] * dims[j + 1];
        if (best == -1 || cost < best) {
          best = cost;
          split[i][j] = k;
        }
      }
      dp.set(i, j, best);
    }
  }
  const int cheapest = dp.value(0, n - 1);
  t.set("cost", cheapest);
  std::string order = parenthesize(dp, split, names, 0, n - 1);
  t.set("order", order);
  return {cheapest, order};
}

void run(const Json& input, Tracer& t) {
  matrix_chain(input["dims"].as_int_vector(), t);
}

ALGOVIZ_TOPIC("dynamic-programming/matrix-chain-multiplication", run)

}  // namespace
