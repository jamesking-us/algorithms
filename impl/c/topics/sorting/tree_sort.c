// Tree sort: insert every value into a binary search tree, then read the tree back in order.
#include "algoviz/topic.h"

// Add value below root, as a new leaf. Equal values go right, so the sort is stable. Returns the root.
static AvNode *insert(AvNodes *nodes, AvNode *root, int value) {
  if (root == NULL) {
    root = av_nodes_create(nodes, value);
    av_nodes_pointer(nodes, "root", root);
    return root;
  }
  AvNode *cur = root;
  while (true) {
    av_nodes_pointer(nodes, "cur", cur);
    if (value < av_node_value(cur)) {
      if (av_node_left(cur) == NULL) {
        av_node_set_left(cur, av_nodes_create(nodes, value));
        break;
      }
      cur = av_node_left(cur);
    } else {
      if (av_node_right(cur) == NULL) {
        av_node_set_right(cur, av_nodes_create(nodes, value));
        break;
      }
      cur = av_node_right(cur);
    }
  }
  av_nodes_drop(nodes, "cur");
  return root;
}

// Write the subtree's values into a from position k, smallest first. Returns the next free position.
static int write_in_order(AvArray *a, AvNodes *nodes, AvNode *node, int k) {
  if (node == NULL) {
    return k;
  }
  k = write_in_order(a, nodes, av_node_left(node), k);
  av_nodes_pointer(nodes, "cur", node);
  int value = av_node_value(node);
  av_array_set(a, k, value);
  av_array_mark(a, k, "done");
  av_node_mark(node, "done");
  return write_in_order(a, nodes, av_node_right(node), k + 1);
}

static void tree_sort(AvArray *a, AvTracer *t) {
  AvNodes *nodes = av_nodes(t, "tree", "tree");
  av_note(t, "Insert each value into a binary search tree: smaller to the left, equal or larger to the right");
  AvNode *root = NULL;
  for (int i = 0; i < av_array_size(a); i++) {
    av_array_pointer(a, "next", i);
    int value = av_array_get(a, i);
    root = insert(nodes, root, value);
    av_array_mark(a, i, "visited");
  }
  av_array_pointer(a, "next", -1);
  av_note(t, "Walk the tree in order (left subtree, node, right subtree) and write each value back");
  write_in_order(a, nodes, root, 0);
  if (root != NULL) {
    av_nodes_drop(nodes, "cur");
  }
}

static void run(const AvJson *input, AvTracer *t) {
  AvArray *a = av_array_json(t, "a", av_get(input, "values"));
  tree_sort(a, t);
}

ALGOVIZ_TOPIC("sorting/tree-sort", run);
