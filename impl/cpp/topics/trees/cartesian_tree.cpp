// A Cartesian tree: a heap by value whose in-order walk gives back the array, built in O(n) with a stack.
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// The Cartesian tree of an array of integers.
//
// The root holds the smallest value. The values to its left in the array form its left
// subtree and those to its right its right subtree, built the same way. So the tree is a
// min-heap by value and, by position, a search tree: an in-order walk reads the array.
// Node i stands for position i (nodes are created in order, so a node's id is its position).
class CartesianTree {
 public:
  CartesianTree(Tracer& t, const std::vector<int>& values)
      : t_(t), values_(t.array("values", values)), nodes_(t.nodes("tree", "tree")), stack_(t.stack("stack")) {
    t.legend("frontier", "On the stack");
    build();
  }

  // The minimum of values[lo..hi]. It is the first node on the way down from the root whose position lies in the range.
  int range_min(int lo, int hi) {
    for (TracedNode* node : marked_) {
      node->mark("done");
    }
    marked_.clear();
    values_.range("query", lo, hi);
    TracedNode* node = root_;
    int position = node->id();
    while (position < lo || position > hi) {
      nodes_.pointer("cur", node);
      node->mark("rejected");
      marked_.push_back(node);
      node = position < lo ? node->right() : node->left();  // the whole range lies on one side
      position = node->id();
    }
    nodes_.pointer("cur", node);
    int smallest = node->value();
    node->mark("path");
    marked_.push_back(node);
    t_.set("min", smallest);
    nodes_.drop("cur");
    return smallest;
  }

  TracedNode* root() const { return root_; }

 private:
  // Add the values from left to right. The stack holds the right spine: the nodes that can still gain a right child.
  void build() {
    for (int i = 0; i < values_.size(); ++i) {
      values_.pointer("i", i);
      int value = values_.get(i);
      TracedNode* node = nodes_.create(value);
      at_.push_back(node);
      // Every spine node with a larger value belongs below the new node: pop them.
      int last = -1;  // the last position popped: the top of the new node's left subtree
      while (!stack_.empty() && values_.less(i, stack_.top())) {
        last = stack_.pop();
        at_[static_cast<std::size_t>(last)]->mark("done");  // off the spine: its subtree is final
      }
      if (stack_.empty()) {
        root_ = node;  // smaller than everything so far
        nodes_.pointer("root", node);
      } else {
        at_[static_cast<std::size_t>(stack_.top())]->set_right(node);
      }
      if (last >= 0) {
        node->set_left(at_[static_cast<std::size_t>(last)]);
      }
      stack_.push(i);
      node->mark("frontier");
    }
    values_.pointer("i", -1);
    t_.note("Every value is in. The nodes left on the stack are the right spine, from the root down");
    while (!stack_.empty()) {
      int position = stack_.pop();
      at_[static_cast<std::size_t>(position)]->mark("done");
    }
  }

  Tracer& t_;
  TracedArray values_;
  TracedNodes nodes_;
  TracedStack stack_;
  std::vector<TracedNode*> at_;  // the node for each position
  TracedNode* root_ = nullptr;
  std::vector<TracedNode*> marked_;  // nodes the last query marked
};

void run(const Json& input, Tracer& t) {
  CartesianTree tree(t, input["values"].as_int_vector());
  for (const Json& query : input["queries"].as_array()) {
    tree.range_min(static_cast<int>(query[0].as_int()), static_cast<int>(query[1].as_int()));
  }
}

ALGOVIZ_TOPIC("trees/cartesian-tree", run)

}  // namespace
