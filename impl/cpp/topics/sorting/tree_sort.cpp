// Tree sort: insert every value into a binary search tree, then read the tree back in order.
#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// Add value below root, as a new leaf. Equal values go right, so the sort is stable. Returns the root.
TracedNode* insert(TracedNodes& nodes, TracedNode* root, int value) {
  if (root == nullptr) {
    root = nodes.create(value);
    nodes.pointer("root", root);
    return root;
  }
  TracedNode* cur = root;
  while (true) {
    nodes.pointer("cur", cur);
    if (value < cur->value()) {
      if (cur->left() == nullptr) {
        cur->set_left(nodes.create(value));
        break;
      }
      cur = cur->left();
    } else {
      if (cur->right() == nullptr) {
        cur->set_right(nodes.create(value));
        break;
      }
      cur = cur->right();
    }
  }
  nodes.drop("cur");
  return root;
}

// Write the subtree's values into a from position k, smallest first. Returns the next free position.
int write_in_order(TracedArray& a, TracedNodes& nodes, TracedNode* node, int k) {
  if (node == nullptr) {
    return k;
  }
  k = write_in_order(a, nodes, node->left(), k);
  nodes.pointer("cur", node);
  int value = node->value();
  a.set(k, value);
  a.mark(k, "done");
  node->mark("done");
  return write_in_order(a, nodes, node->right(), k + 1);
}

void tree_sort(TracedArray& a, Tracer& t) {
  TracedNodes nodes = t.nodes("tree", "tree");
  t.note("Insert each value into a binary search tree: smaller to the left, equal or larger to the right");
  TracedNode* root = nullptr;
  for (int i = 0; i < a.size(); ++i) {
    a.pointer("next", i);
    int value = a.get(i);
    root = insert(nodes, root, value);
    a.mark(i, "visited");
  }
  a.pointer("next", -1);
  t.note("Walk the tree in order (left subtree, node, right subtree) and write each value back");
  write_in_order(a, nodes, root, 0);
  if (root != nullptr) {
    nodes.drop("cur");
  }
}

void run(const Json& input, Tracer& t) {
  TracedArray a = t.array("a", input["values"]);
  tree_sort(a, t);
}

ALGOVIZ_TOPIC("sorting/tree-sort", run)

}  // namespace
