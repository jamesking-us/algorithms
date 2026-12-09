// A Fibonacci heap: a lazy min-heap that tidies up only when the minimum is taken out.
#include <algorithm>
#include <map>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// A min-heap of distinct integers as a list of heap-ordered trees, the root list.
//
// Insert only adds a one-node tree to the root list. Extract-min does the postponed work: it
// consolidates the roots until no two have the same degree. Decrease-key cuts a node that has
// become smaller than its parent and makes it a root; a parent that loses a second child is cut as
// well, which keeps every tree bushy. A node that has lost one child is marked, and drawn black.
class FibonacciHeap {
 public:
  FibonacciHeap(Tracer& t, TracedNodes& nodes) : t_(t), nodes_(nodes), head_(nodes.create(0, "H")) {}

  // Add a one-node tree to the root list, and nothing more.
  void insert(int key) {
    TracedNode* x = nodes_.create(key);
    parent_.resize(static_cast<std::size_t>(x->id()) + 1, nullptr);
    marked_.resize(static_cast<std::size_t>(x->id()) + 1, false);
    by_key_[key] = x;
    roots_.push_back(x);
    head_->set_children(roots_);
    if (min_ == nullptr) {
      set_min(x);
    } else {
      const int x_key = x->value();
      const int min_key = min_->value();
      if (x_key < min_key) set_min(x);
    }
    size_++;
    show_size();
  }

  // Take out the minimum root, make its children roots, then consolidate.
  void extract_min() {
    TracedNode* z = min_;
    if (z == nullptr) {
      t_.note("The heap is empty: nothing to extract");
      return;
    }
    const int key = z->peek();
    t_.set("extracted", key);
    by_key_.erase(key);
    const std::vector<TracedNode*> children = z->children();
    z->set_children({});
    for (TracedNode* child : children) {
      parent_[child->id()] = nullptr;
      unmark(child);
    }
    const auto at = std::find(roots_.begin(), roots_.end(), z);
    const auto place = roots_.erase(at);
    roots_.insert(place, children.begin(), children.end());
    head_->set_children(roots_);
    nodes_.free(z);
    size_--;
    if (!roots_.empty()) {
      consolidate();
    } else {
      set_min(nullptr);
    }
    show_size();
  }

  // Lower a key. If it is now smaller than its parent's, cut it off and make it a root.
  void decrease_key(int key, int smaller) {
    TracedNode* x = by_key_.at(key);
    by_key_.erase(key);
    by_key_[smaller] = x;
    x->set_value(smaller);
    TracedNode* p = parent_[x->id()];
    if (p != nullptr) {
      const int parent_key = p->value();
      if (smaller < parent_key) {
        t_.note(std::to_string(smaller) + " is now smaller than its parent " + std::to_string(parent_key) + ": cut it off");
        cut(x, p);
        cascading_cut(p);
      } else {
        t_.note(std::to_string(smaller) + " is not smaller than its parent " + std::to_string(parent_key) +
                ": the order holds, nothing moves");
      }
    }
    const int min_key = min_->value();
    if (smaller < min_key) set_min(x);
    show_size();
  }

 private:
  void show_size() {
    t_.set("size", size_);
    t_.set("roots", static_cast<int>(roots_.size()));
  }

  void set_min(TracedNode* x) {
    min_ = x;
    nodes_.pointer("min", x);
  }

  // Link roots of equal degree until every degree occurs once. A[d] is the root of degree d seen so far.
  void consolidate() {
    t_.note("Consolidate: link roots of the same degree until no two are left");
    std::vector<TracedNode*> table;
    const std::vector<TracedNode*> snapshot = roots_;
    for (TracedNode* w : snapshot) {
      nodes_.pointer("w", w);
      TracedNode* x = w;
      std::size_t d = static_cast<std::size_t>(x->child_count());
      while (d < table.size() && table[d] != nullptr) {
        TracedNode* y = table[d];
        const int x_key = x->value();
        const int y_key = y->value();
        if (y_key < x_key) std::swap(x, y);
        link(y, x);
        table[d] = nullptr;
        nodes_.drop("A[" + std::to_string(d) + "]");
        d++;
      }
      if (table.size() <= d) table.resize(d + 1, nullptr);
      table[d] = x;
      nodes_.pointer("A[" + std::to_string(d) + "]", x);
    }
    nodes_.drop("w");
    for (std::size_t d = 0; d < table.size(); d++) {
      if (table[d] != nullptr) nodes_.drop("A[" + std::to_string(d) + "]");
    }
    // The new minimum is one of the few roots left.
    TracedNode* best = roots_[0];
    int best_key = best->value();
    for (std::size_t k = 1; k < roots_.size(); k++) {
      const int key = roots_[k]->value();
      if (key < best_key) {
        best = roots_[k];
        best_key = key;
      }
    }
    set_min(best);
  }

  // Root y, with the larger key, becomes the last child of root x.
  void link(TracedNode* y, TracedNode* x) {
    roots_.erase(std::find(roots_.begin(), roots_.end(), y));
    std::vector<TracedNode*> children = x->children();
    children.push_back(y);
    x->set_children(children);
    head_->set_children(roots_);
    parent_[y->id()] = x;
    unmark(y);
  }

  // Move x, with its subtree, from under p to the root list.
  void cut(TracedNode* x, TracedNode* p) {
    std::vector<TracedNode*> rest;
    for (TracedNode* child : p->children()) {
      if (child != x) rest.push_back(child);
    }
    p->set_children(rest);
    roots_.push_back(x);
    head_->set_children(roots_);
    parent_[x->id()] = nullptr;
    unmark(x);
  }

  // y has just lost a child. The first time, mark it; the second time, cut it too and go up.
  void cascading_cut(TracedNode* y) {
    TracedNode* z = parent_[y->id()];
    if (z == nullptr) return;  // a root may lose any number of children
    if (!marked_[y->id()]) {
      marked_[y->id()] = true;
      y->colour("black");
      t_.note(std::to_string(y->peek()) + " has lost a child: mark it");
    } else {
      t_.note(std::to_string(y->peek()) + " was marked and has lost a second child: cut it too");
      cut(y, z);
      cascading_cut(z);
    }
  }

  void unmark(TracedNode* x) {
    if (marked_[x->id()]) {
      marked_[x->id()] = false;
      x->colour("");
    }
  }

  Tracer& t_;
  TracedNodes& nodes_;
  TracedNode* head_;
  std::vector<TracedNode*> roots_;
  TracedNode* min_ = nullptr;
  std::vector<TracedNode*> parent_;  // by node number
  std::vector<bool> marked_;
  std::map<int, TracedNode*> by_key_;  // to find the node an operation names
  int size_ = 0;
};

void run(const Json& input, Tracer& t) {
  TracedNodes nodes = t.nodes("heap", "tree");
  FibonacciHeap heap(t, nodes);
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

ALGOVIZ_TOPIC("trees/fibonacci-heap", run)

}  // namespace
