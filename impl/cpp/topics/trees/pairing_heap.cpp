// A pairing heap: a min-heap as one multiway tree, tidied up by pairing the root's children when the root is removed.
#include <algorithm>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// A min-heap of distinct integers as one heap-ordered tree in which a node may have any number of children.
//
// Two trees meld in one comparison: the root with the larger key becomes the first child of
// the other. Insert and decrease-key are a meld each. Delete-min removes the root and must
// meld its children back into one tree, which it does in two passes: meld them in pairs from
// left to right, then meld the results from right to left. The tree hangs under the head H;
// while the root is being replaced, the trees waiting to be melded hang there side by side.
class PairingHeap {
 public:
  PairingHeap(Tracer& t, TracedNodes& nodes) : t_(t), nodes_(nodes), head_(nodes.create(0, "H")) {
    parent_.push_back(nullptr);  // the head's own entry
  }

  // A new key is a tree of one node: meld it with the root.
  void insert(int key) {
    TracedNode* node = nodes_.create(key);
    parent_.push_back(nullptr);
    by_key_[key] = node;
    if (root_ == nullptr) {
      set_root(node);
    } else {
      head_->set_children({root_, node});
      set_root(meld(root_, node));
    }
    size_++;
    t_.set("size", size_);
  }

  // Lower a key. Unless the node is the root, cut it out with its subtree and meld that with the root.
  void decrease_key(int key, int smaller) {
    TracedNode* x = by_key_.at(key);
    by_key_.erase(key);
    by_key_[smaller] = x;
    x->set_value(smaller);
    TracedNode* p = parent_of(x);
    if (p == nullptr) {
      return;  // the root only gets smaller: the order holds
    }
    t_.note("Cut " + std::to_string(smaller) + " from its parent " + std::to_string(p->peek()) +
            " and meld it with the root");
    std::vector<TracedNode*> siblings = p->children();
    siblings.erase(std::find(siblings.begin(), siblings.end(), x));
    p->set_children(siblings);
    parent_of(x) = nullptr;
    head_->set_children({root_, x});
    set_root(meld(root_, x));
  }

  // Remove the root, then meld its children back into one tree in two passes.
  std::optional<int> extract_min() {
    if (root_ == nullptr) {
      t_.note("The heap is empty: nothing to extract");
      return std::nullopt;
    }
    TracedNode* top = root_;
    const int key = top->peek();
    t_.set("extracted", key);
    by_key_.erase(key);
    std::vector<TracedNode*> trees = top->children();
    top->set_children({});
    head_->set_children(trees);
    nodes_.free(top);
    for (TracedNode* tree : trees) parent_of(tree) = nullptr;
    size_--;
    t_.set("size", size_);
    if (trees.size() <= 1) {
      set_root(trees.empty() ? nullptr : trees[0]);  // nothing to pair
      return key;
    }

    // First pass, left to right: meld the first two trees, then the next two, and so on.
    t_.note("First pass: meld the " + std::to_string(trees.size()) + " subtrees in pairs, from left to right");
    std::vector<TracedNode*> paired;
    std::size_t i = 0;
    while (i + 1 < trees.size()) {
      nodes_.pointer("a", trees[i]);
      nodes_.pointer("b", trees[i + 1]);
      paired.push_back(meld(trees[i], trees[i + 1]));
      std::vector<TracedNode*> waiting = paired;
      waiting.insert(waiting.end(), trees.begin() + static_cast<long>(i) + 2, trees.end());
      head_->set_children(waiting);
      i += 2;
    }
    if (i < trees.size()) {
      paired.push_back(trees[i]);  // an odd one out waits for the second pass
    }
    nodes_.drop("a");
    nodes_.drop("b");

    // Second pass, right to left: meld each tree into the one built from those after it.
    t_.note("Second pass: meld the " + std::to_string(paired.size()) + " trees into one, from right to left");
    TracedNode* whole = paired.back();
    paired.pop_back();
    while (!paired.empty()) {
      nodes_.pointer("a", paired.back());
      nodes_.pointer("b", whole);
      TracedNode* next = paired.back();
      paired.pop_back();
      whole = meld(next, whole);
      std::vector<TracedNode*> waiting = paired;
      waiting.push_back(whole);
      head_->set_children(waiting);
    }
    nodes_.drop("a");
    nodes_.drop("b");
    set_root(whole);
    return key;
  }

 private:
  TracedNode*& parent_of(const TracedNode* node) { return parent_[static_cast<std::size_t>(node->id())]; }

  // Two trees become one: the root with the larger key becomes the first child of the other.
  TracedNode* meld(TracedNode* a, TracedNode* b) {
    const int a_key = a->value();
    const int b_key = b->value();
    if (b_key < a_key) {
      std::swap(a, b);
    }
    std::vector<TracedNode*> children{b};
    for (TracedNode* child : a->children()) children.push_back(child);
    a->set_children(children);
    parent_of(b) = a;
    return a;
  }

  void set_root(TracedNode* root) {
    root_ = root;
    if (root == nullptr) {
      head_->set_children({});
    } else {
      head_->set_children({root});
    }
    nodes_.pointer("root", root);
  }

  Tracer& t_;
  TracedNodes& nodes_;
  TracedNode* head_;
  TracedNode* root_ = nullptr;
  std::vector<TracedNode*> parent_;      // by node number
  std::map<int, TracedNode*> by_key_;    // to find the node an operation names
  int size_ = 0;
};

void run(const Json& input, Tracer& t) {
  TracedNodes nodes = t.nodes("heap", "tree");
  PairingHeap heap(t, nodes);
  for (const Json& operation : input["operations"].as_array()) {
    const std::string& name = operation[0].as_string();
    if (name == "insert") {
      heap.insert(static_cast<int>(operation[1].as_int()));
    } else if (name == "extract_min") {
      heap.extract_min();
    } else if (name == "decrease") {
      heap.decrease_key(static_cast<int>(operation[1].as_int()), static_cast<int>(operation[2].as_int()));
    }
  }
}

ALGOVIZ_TOPIC("trees/pairing-heap", run)

}  // namespace
