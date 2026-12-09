// Fractional knapsack: fill a knapsack with the most value when items can be cut, by taking the best value per weight first.
#include <algorithm>
#include <cstdint>
#include <numeric>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

const int WEIGHT = 0, VALUE = 1, TAKEN = 2;  // the columns of the table

// What was packed: the weight taken of each item, and the value of it all.
struct Packed {
  std::vector<int> taken;
  double total;
};

// Items are named A, B, C, ... in input order.
std::string name(int k) { return std::string(1, static_cast<char>('A' + k)); }

// Return the weight taken of each item, and the value of what was taken. Weights are positive.
Packed fractional_knapsack(const std::vector<int>& weights, const std::vector<int>& values, int capacity, Tracer& t) {
  const int n = static_cast<int>(weights.size());
  std::vector<int> order(n);
  std::iota(order.begin(), order.end(), 0);
  // Best value per unit of weight first; equal ratios stay in input order.
  std::stable_sort(order.begin(), order.end(), [&](int i, int j) {
    // values[i] / weights[i] > values[j] / weights[j]. Multiplying both sides by the two weights
    // compares the same thing with nothing rounded.
    return std::int64_t{values[i]} * weights[j] > std::int64_t{values[j]} * weights[i];
  });
  std::vector<std::string> names;
  for (int k : order) {
    names.push_back(name(k));
  }
  TracedGrid table = t.table("items", names, {"w", "v", "take"});
  for (int row = 0; row < n; row++) {
    table.set(row, WEIGHT, weights[order[row]]);
    table.set(row, VALUE, values[order[row]]);
  }

  std::vector<int> taken(n, 0);
  double total = 0.0;
  int room = capacity;
  t.set("room", room);
  for (int row = 0; row < n; row++) {
    const int k = order[row];
    const int weight = table.get(row, WEIGHT);
    const int take = std::min(weight, room);
    taken[k] = take;
    table.set(row, TAKEN, take);
    if (take == 0) {
      table.mark(row, TAKEN, "rejected");  // the knapsack is already full
      continue;
    }
    table.mark(row, TAKEN, "path");
    if (take < weight) {
      t.note("Item " + name(k) + " does not fit whole: take " + std::to_string(take) + " of its " +
             std::to_string(weight) + ", and the same share of its value");
    }
    total += static_cast<double>(values[k]) * take / weight;
    room -= take;
    t.set("room", room);
    t.set("total value", total);
  }
  return {taken, total};
}

void run(const Json& input, Tracer& t) {
  fractional_knapsack(input["weights"].as_int_vector(), input["values"].as_int_vector(),
                      static_cast<int>(input["capacity"].as_int()), t);
}

ALGOVIZ_TOPIC("dynamic-programming/fractional-knapsack", run)

}  // namespace
