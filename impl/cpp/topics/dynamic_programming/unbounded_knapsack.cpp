// Unbounded knapsack: the most valuable load that fits, when every item can be taken as often as you like.
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// Return the items, by index and with repeats, of a most valuable load whose total weight fits in capacity.
std::vector<int> unbounded_knapsack(TracedArray& weights, TracedArray& values, int capacity, Tracer& t) {
  const int n = weights.size();
  TracedArray best = t.array("best", std::vector<int>(static_cast<std::size_t>(capacity + 1), 0));
  // best[c]: the most value that fits in capacity c

  for (int c = 1; c <= capacity; c++) {
    best.pointer("capacity", c);
    int top = 0;  // leave the knapsack empty
    for (int k = 0; k < n; k++) {
      int weight = weights.get(k);
      if (weight <= c) {
        int rest = best.get(c - weight);  // fill what is left after one copy of item k
        int value = values.get(k);
        if (rest + value > top) {
          top = rest + value;
        }
      }
    }
    best.set(c, top);
  }
  best.pointer("capacity", -1);
  t.set("best value", best.peek(capacity));

  // Walk back: at each capacity find an item whose copy, added to the best for what remains, gives the best.
  std::vector<int> taken;
  int c = capacity;
  while (c > 0) {
    int found = -1;
    for (int k = 0; k < n; k++) {
      int weight = weights.peek(k);
      if (weight <= c && best.peek(c - weight) + values.peek(k) == best.peek(c)) {
        found = k;
        break;
      }
    }
    if (found == -1) {
      break;  // nothing fits in what is left
    }
    best.mark(c, "path");
    weights.mark(found, "path");
    values.mark(found, "path");
    taken.push_back(found);
    c -= weights.peek(found);
  }
  if (c > 0) {
    t.set("left empty", c);
  }
  std::string items;
  for (std::size_t k = 0; k < taken.size(); k++) {
    items += (k == 0 ? "" : ", ") + std::to_string(taken[k]);
  }
  t.set("items", items);
  return taken;
}

void run(const Json& input, Tracer& t) {
  TracedArray weights = t.array("weights", input["weights"]);
  TracedArray values = t.array("values", input["values"]);
  unbounded_knapsack(weights, values, static_cast<int>(input["capacity"].as_int()), t);
}

ALGOVIZ_TOPIC("dynamic-programming/unbounded-knapsack", run)

}  // namespace
