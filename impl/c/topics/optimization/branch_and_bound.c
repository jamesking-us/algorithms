// Branch and bound for the 0/1 knapsack: search the tree of take-or-skip choices, pruning every branch whose
// bound cannot beat the best packing found.
#include "algoviz/topic.h"

typedef AV_VEC(bool) Choices;

// Item numbers, the most valuable per unit of weight first. Equal ratios keep their input order.
static int *by_value_per_weight(const int *weights, const int *values, int n) {
  int *order = AV_NEW(int, n);
  for (int k = 0; k < n; k++) order[k] = k;
  for (int i = 1; i < n; i++) {
    // values[a] / weights[a] > values[b] / weights[b], compared without division
    for (int k = i; k > 0 && values[order[k]] * weights[order[k - 1]] > values[order[k - 1]] * weights[order[k]]; k--) {
      const int swap = order[k];
      order[k] = order[k - 1];
      order[k - 1] = swap;
    }
  }
  return order;
}

// Items already sorted by value per unit of weight, and the search over them.
typedef struct {
  AvGrid *items;
  AvNodes *nodes;
  AvTracer *t;
  const char **labels;
  const int *weights;
  const int *values;
  int count;
  int capacity;
  int best;            // the incumbent: the most valuable packing found so far (the empty one to begin with)
  Choices best_taken;  // the choices on the way down to it
  Choices taken;       // the choices on the way down to the node being explored
} Knapsack;

// The fractional relaxation: fill the room left greedily and take a fraction of the first item that does not fit.
// No packing below this node can be worth more. Values are whole numbers, so the bound is rounded down.
static int bound(const Knapsack *ks, int level, int weight, int value) {
  int room = ks->capacity - weight;
  int total = value;
  int k = level;
  while (k < ks->count && ks->weights[k] <= room) {
    room -= ks->weights[k];
    total += ks->values[k];
    k++;
  }
  if (k < ks->count) total += ks->values[k] * room / ks->weights[k];
  return total;
}

// Explore the node that has decided the first `level` items, holding this weight and value.
static void search(Knapsack *ks, AvNode *node, int level, int weight, int value) {
  av_node_mark(node, "active");
  if (value > ks->best) {
    // Every node is a packing that fits: the items taken so far.
    ks->best = value;
    ks->best_taken.len = 0;
    for (int k = 0; k < ks->taken.len; k++) av_push(&ks->best_taken, ks->taken.items[k]);
    av_set(ks->t, "best", av_int(ks->best));
  }
  if (level == ks->count) {
    av_node_mark(node, "visited");
    return;
  }
  const int limit = bound(ks, level, weight, value);
  av_node_note(node, av_format("≤%d", limit));
  if (limit == value) {
    // No item below fits in the room left, so this node's packing is the best its branch holds.
    av_note(ks->t, "Nothing more fits below this node: its packing is complete");
    av_node_mark(node, "visited");
    return;
  }
  if (limit <= ks->best) {
    av_notef(ks->t, "Bound %d cannot beat the best packing, %d: prune", limit, ks->best);
    av_node_mark(node, "rejected");
    return;
  }

  av_grid_mark(ks->items, level, 0, "active");
  const char *label = ks->labels[level];
  if (weight + ks->weights[level] <= ks->capacity) {
    const int taken = value + ks->values[level];
    AvNode *take = av_nodes_create_label(ks->nodes, taken, av_format("+%s %d", label, taken));
    av_node_set_left(node, take);
    av_push(&ks->taken, true);
    search(ks, take, level + 1, weight + ks->weights[level], taken);
    ks->taken.len--;
  } else {
    // Taking the item would break the weight limit: that branch does not exist.
    AvNode *heavy = av_nodes_create_label(ks->nodes, value, av_format("+%s over", label));
    av_node_set_left(node, heavy);
    av_node_mark(heavy, "rejected");
  }
  AvNode *skip = av_nodes_create_label(ks->nodes, value, av_format("-%s %d", label, value));
  av_node_set_right(node, skip);
  av_push(&ks->taken, false);
  search(ks, skip, level + 1, weight, value);
  ks->taken.len--;
  av_grid_mark(ks->items, level, 0, "idle");
  av_node_mark(node, "visited");
}

static void run(const AvJson *input, AvTracer *t) {
  const AvJson *given = av_get(input, "items");
  const int capacity = (int)av_get_int(input, "capacity");
  const int n = av_len(given);
  int *given_weights = AV_NEW(int, n);
  int *given_values = AV_NEW(int, n);
  for (int k = 0; k < n; k++) {
    const AvJson *item = av_at(given, k);
    given_weights[k] = (int)av_get_int(item, "weight");
    given_values[k] = (int)av_get_int(item, "value");
  }
  const int *order = by_value_per_weight(given_weights, given_values, n);
  const char **labels = AV_NEW(const char *, n);
  int *weights = AV_NEW(int, n);
  int *values = AV_NEW(int, n);
  for (int i = 0; i < n; i++) {
    const int k = order[i];
    labels[i] = av_get_str(av_at(given, k), "label");
    weights[i] = given_weights[k];
    values[i] = given_values[k];
  }
  const char *columns[] = {"weight", "value", "value per weight"};
  AvGrid *items = av_table(t, "items", labels, n, columns, 3);
  for (int r = 0; r < n; r++) {
    av_grid_set(items, r, 0, weights[r]);
    av_grid_set(items, r, 1, values[r]);
    av_grid_set_real(items, r, 2, (double)values[r] / weights[r]);
  }
  av_set(t, "capacity", av_int(capacity));
  av_legend(t, "rejected", "Pruned");
  av_legend(t, "path", "Best packing");
  AvNodes *nodes = av_nodes(t, "search tree", "tree");
  Knapsack knapsack = {items, nodes, t, labels, weights, values, n, capacity, 0, {0}, {0}};
  av_set(t, "best", av_int(0));
  AvNode *root = av_nodes_create_label(nodes, 0, "start 0");
  search(&knapsack, root, 0, 0, 0);

  // The answer: the path from the root down to the node that set the final incumbent.
  AvNode *node = root;
  av_node_mark(node, "path");
  for (int k = 0; k < knapsack.best_taken.len; k++) {
    node = knapsack.best_taken.items[k] ? av_node_left(node) : av_node_right(node);
    av_node_mark(node, "path");
  }
  av_notef(t, "Best packing: value %d", knapsack.best);
}

ALGOVIZ_TOPIC("optimization/branch-and-bound", run);
