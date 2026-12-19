// A Cartesian tree: a heap by value whose in-order walk gives back the array, built in O(n) with a stack.
#include "algoviz/topic.h"

typedef AV_VEC(AvNode *) NodeList;

// The Cartesian tree of an array of integers.
//
// The root holds the smallest value. The values to its left in the array form its left
// subtree and those to its right its right subtree, built the same way. So the tree is a
// min-heap by value and, by position, a search tree: an in-order walk reads the array.
// Node i stands for position i (nodes are created in order, so a node's id is its position).
typedef struct {
  AvTracer *t;
  AvArray *values;
  AvNodes *nodes;
  AvStack *stack;
  NodeList at;  // the node for each position
  AvNode *root;
  NodeList marked;  // nodes the last query marked
} CartesianTree;

// Add the values from left to right. The stack holds the right spine: the nodes that can still gain a right child.
static void build(CartesianTree *tree) {
  for (int i = 0; i < av_array_size(tree->values); ++i) {
    av_array_pointer(tree->values, "i", i);
    int value = av_array_get(tree->values, i);
    AvNode *node = av_nodes_create(tree->nodes, value);
    av_push(&tree->at, node);
    // Every spine node with a larger value belongs below the new node: pop them.
    int last = -1;  // the last position popped: the top of the new node's left subtree
    while (!av_stack_empty(tree->stack) && av_array_less(tree->values, i, av_stack_top(tree->stack))) {
      last = av_stack_pop(tree->stack);
      av_node_mark(tree->at.items[last], "done");  // off the spine: its subtree is final
    }
    if (av_stack_empty(tree->stack)) {
      tree->root = node;  // smaller than everything so far
      av_nodes_pointer(tree->nodes, "root", node);
    } else {
      av_node_set_right(tree->at.items[av_stack_top(tree->stack)], node);
    }
    if (last >= 0) {
      av_node_set_left(node, tree->at.items[last]);
    }
    av_stack_push(tree->stack, i);
    av_node_mark(node, "frontier");
  }
  av_array_pointer(tree->values, "i", -1);
  av_note(tree->t, "Every value is in. The nodes left on the stack are the right spine, from the root down");
  while (!av_stack_empty(tree->stack)) {
    int position = av_stack_pop(tree->stack);
    av_node_mark(tree->at.items[position], "done");
  }
}

// The minimum of values[lo..hi]. It is the first node on the way down from the root whose position lies in the range.
static int range_min(CartesianTree *tree, int lo, int hi) {
  for (int k = 0; k < tree->marked.len; k++) {
    av_node_mark(tree->marked.items[k], "done");
  }
  tree->marked.len = 0;
  av_array_range(tree->values, "query", lo, hi);
  AvNode *node = tree->root;
  int position = av_node_id(node);
  while (position < lo || position > hi) {
    av_nodes_pointer(tree->nodes, "cur", node);
    av_node_mark(node, "rejected");
    av_push(&tree->marked, node);
    node = position < lo ? av_node_right(node) : av_node_left(node);  // the whole range lies on one side
    position = av_node_id(node);
  }
  av_nodes_pointer(tree->nodes, "cur", node);
  int smallest = av_node_value(node);
  av_node_mark(node, "path");
  av_push(&tree->marked, node);
  av_set(tree->t, "min", av_int(smallest));
  av_nodes_drop(tree->nodes, "cur");
  return smallest;
}

static void run(const AvJson *input, AvTracer *t) {
  CartesianTree tree = {t, NULL, NULL, NULL, {0}, NULL, {0}};
  tree.values = av_array_json(t, "values", av_get(input, "values"));
  tree.nodes = av_nodes(t, "tree", "tree");
  tree.stack = av_stack(t, "stack", NULL);
  av_legend(t, "frontier", "On the stack");
  build(&tree);
  const AvJson *queries = av_get(input, "queries");
  for (int q = 0; q < av_len(queries); q++) {
    range_min(&tree, (int)av_at_int(av_at(queries, q), 0), (int)av_at_int(av_at(queries, q), 1));
  }
}

ALGOVIZ_TOPIC("trees/cartesian-tree", run);
