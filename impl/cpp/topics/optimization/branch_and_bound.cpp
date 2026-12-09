// Branch and bound for the 0/1 knapsack: search the tree of take-or-skip choices, pruning every branch whose
// bound cannot beat the best packing found.
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// Item numbers, the most valuable per unit of weight first. Equal ratios keep their input order.
std::vector<int> by_value_per_weight(const std::vector<int>& weights, const std::vector<int>& values) {
  std::vector<int> order;
  for (int k = 0; k < static_cast<int>(weights.size()); k++) order.push_back(k);
  for (int i = 1; i < static_cast<int>(order.size()); i++) {
    // values[a] / weights[a] > values[b] / weights[b], compared without division
    for (int k = i; k > 0 && values[order[k]] * weights[order[k - 1]] > values[order[k - 1]] * weights[order[k]]; k--) {
      std::swap(order[k], order[k - 1]);
    }
  }
  return order;
}

// Items already sorted by value per unit of weight, and the search over them.
class Knapsack {
 public:
  Knapsack(TracedGrid& items, TracedNodes& nodes, Tracer& t, std::vector<std::string> labels, std::vector<int> weights,
           std::vector<int> values, int capacity)
      : items_(items), nodes_(nodes), t_(t), labels_(std::move(labels)), weights_(std::move(weights)),
        values_(std::move(values)), capacity_(capacity) {}

  int best = 0;                  // the incumbent: the most valuable packing found so far (the empty one to begin with)
  std::vector<bool> best_taken;  // the choices on the way down to it

  // The fractional relaxation: fill the room left greedily and take a fraction of the first item that does not fit.
  // No packing below this node can be worth more. Values are whole numbers, so the bound is rounded down.
  int bound(int level, int weight, int value) const {
    int room = capacity_ - weight;
    int total = value;
    int k = level;
    while (k < count() && weights_[k] <= room) {
      room -= weights_[k];
      total += values_[k];
      k++;
    }
    if (k < count()) total += values_[k] * room / weights_[k];
    return total;
  }

  // Explore the node that has decided the first `level` items, holding this weight and value.
  void search(TracedNode* node, int level, int weight, int value) {
    node->mark("active");
    if (value > best) {
      // Every node is a packing that fits: the items taken so far.
      best = value;
      best_taken = taken_;
      t_.set("best", best);
    }
    if (level == count()) {
      node->mark("visited");
      return;
    }
    const int limit = bound(level, weight, value);
    node->note("≤" + std::to_string(limit));
    if (limit == value) {
      // No item below fits in the room left, so this node's packing is the best its branch holds.
      t_.note("Nothing more fits below this node: its packing is complete");
      node->mark("visited");
      return;
    }
    if (limit <= best) {
      t_.note("Bound " + std::to_string(limit) + " cannot beat the best packing, " + std::to_string(best) + ": prune");
      node->mark("rejected");
      return;
    }

    items_.mark(level, 0, "active");
    const std::string& label = labels_[level];
    if (weight + weights_[level] <= capacity_) {
      const int taken = value + values_[level];
      TracedNode* take = nodes_.create(taken, "+" + label + " " + std::to_string(taken));
      node->set_left(take);
      taken_.push_back(true);
      search(take, level + 1, weight + weights_[level], taken);
      taken_.pop_back();
    } else {
      // Taking the item would break the weight limit: that branch does not exist.
      TracedNode* heavy = nodes_.create(value, "+" + label + " over");
      node->set_left(heavy);
      heavy->mark("rejected");
    }
    TracedNode* skip = nodes_.create(value, "-" + label + " " + std::to_string(value));
    node->set_right(skip);
    taken_.push_back(false);
    search(skip, level + 1, weight, value);
    taken_.pop_back();
    items_.mark(level, 0, "idle");
    node->mark("visited");
  }

 private:
  int count() const { return static_cast<int>(weights_.size()); }

  TracedGrid& items_;
  TracedNodes& nodes_;
  Tracer& t_;
  std::vector<std::string> labels_;
  std::vector<int> weights_;
  std::vector<int> values_;
  int capacity_;
  std::vector<bool> taken_;  // the choices on the way down to the node being explored
};

void run(const Json& input, Tracer& t) {
  const Json& given = input["items"];
  const int capacity = static_cast<int>(input["capacity"].as_int());
  std::vector<int> given_weights;
  std::vector<int> given_values;
  for (const Json& item : given.as_array()) {
    given_weights.push_back(static_cast<int>(item["weight"].as_int()));
    given_values.push_back(static_cast<int>(item["value"].as_int()));
  }
  const std::vector<int> order = by_value_per_weight(given_weights, given_values);
  std::vector<std::string> labels;
  std::vector<int> weights;
  std::vector<int> values;
  for (const int k : order) {
    labels.push_back(given[k]["label"].as_string());
    weights.push_back(given_weights[k]);
    values.push_back(given_values[k]);
  }
  TracedGrid items = t.table("items", labels, {"weight", "value", "value per weight"});
  for (int r = 0; r < static_cast<int>(order.size()); r++) {
    items.set(r, 0, weights[r]);
    items.set(r, 1, values[r]);
    items.set_real(r, 2, static_cast<double>(values[r]) / weights[r]);
  }
  t.set("capacity", capacity);
  t.legend("rejected", "Pruned");
  t.legend("path", "Best packing");
  TracedNodes nodes = t.nodes("search tree", "tree");
  Knapsack knapsack(items, nodes, t, labels, weights, values, capacity);
  t.set("best", 0);
  TracedNode* root = nodes.create(0, "start 0");
  knapsack.search(root, 0, 0, 0);

  // The answer: the path from the root down to the node that set the final incumbent.
  TracedNode* node = root;
  node->mark("path");
  for (const bool taken : knapsack.best_taken) {
    node = taken ? node->left() : node->right();
    node->mark("path");
  }
  t.note("Best packing: value " + std::to_string(knapsack.best));
}

ALGOVIZ_TOPIC("optimization/branch-and-bound", run);

}  // namespace
