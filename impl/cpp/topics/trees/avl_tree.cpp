// An AVL tree: a binary search tree that rotates after every insert to stay balanced.
#include <algorithm>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

class AvlTree {
 public:
  explicit AvlTree(Tracer& t) : t_(t), nodes_(t.nodes("tree", "tree")) {}

  // Add a key and restore the balance. Returns false if it was already there.
  bool insert(int key) {
    if (root_ == nullptr) {
      root_ = create(key);
      nodes_.pointer("root", root_);
      return true;
    }
    // Walk down as in any binary search tree, remembering the path.
    std::vector<TracedNode*> path;
    TracedNode* cur = root_;
    while (true) {
      nodes_.pointer("cur", cur);
      int here = cur->value();
      if (key == here) {
        nodes_.drop("cur");
        return false;
      }
      path.push_back(cur);
      if (key < here) {
        if (cur->left() == nullptr) {
          cur->set_left(create(key));
          break;
        }
        cur = cur->left();
      } else {
        if (cur->right() == nullptr) {
          cur->set_right(create(key));
          break;
        }
        cur = cur->right();
      }
    }
    nodes_.drop("cur");

    // Walk back up the path: only these nodes have a subtree that grew.
    while (!path.empty()) {
      TracedNode* node = path.back();
      path.pop_back();
      TracedNode* top = rebalance(node);
      if (top != node) {
        // A rotation put another node on top of this subtree: tell whoever points to it.
        if (path.empty()) {
          root_ = top;
          nodes_.pointer("root", root_);
        } else if (path.back()->left() == node) {
          path.back()->set_left(top);
        } else {
          path.back()->set_right(top);
        }
        node->mark("idle");
      }
    }
    return true;
  }

  // Is the key in the tree? The same search as in any binary search tree.
  bool contains(int key) {
    if (root_ == nullptr) {
      return false;
    }
    TracedNode* cur = root_;
    bool found = false;
    while (cur != nullptr && !found) {
      nodes_.pointer("cur", cur);
      int here = cur->value();
      if (key == here) {
        found = true;
      } else if (key < here) {
        cur = cur->left();
      } else {
        cur = cur->right();
      }
    }
    nodes_.drop("cur");
    return found;
  }

  // The number of levels in the subtree under `node`; 0 for an empty subtree.
  int height(const TracedNode* node) const { return node == nullptr ? 0 : heights_[node->id()]; }

  TracedNode* root() const { return root_; }

  // The keys in increasing order, untraced.
  std::vector<int> to_vector() const {
    std::vector<int> keys;
    std::vector<TracedNode*> stack;
    TracedNode* node = root_;
    while (!stack.empty() || node != nullptr) {
      while (node != nullptr) {
        stack.push_back(node);
        node = node->left();
      }
      node = stack.back();
      stack.pop_back();
      keys.push_back(node->peek());
      node = node->right();
    }
    return keys;
  }

 private:
  // Rotate if one side of `node` is two levels taller. Returns the top of the subtree.
  TracedNode* rebalance(TracedNode* node) {
    update_height(node);
    int balance = height(node->left()) - height(node->right());
    if (balance > 1) {
      node->mark("active");
      TracedNode* child = node->left();
      if (height(child->left()) >= height(child->right())) {
        t_.note("Left-left case: rotate right at " + std::to_string(node->peek()));
      } else {
        t_.note("Left-right case: rotate left at " + std::to_string(child->peek()) + ", then right at " +
                std::to_string(node->peek()));
        child = rotate_left(child);
        node->set_left(child);
      }
      return rotate_right(node);
    }
    if (balance < -1) {
      node->mark("active");
      TracedNode* child = node->right();
      if (height(child->right()) >= height(child->left())) {
        t_.note("Right-right case: rotate left at " + std::to_string(node->peek()));
      } else {
        t_.note("Right-left case: rotate right at " + std::to_string(child->peek()) + ", then left at " +
                std::to_string(node->peek()));
        child = rotate_right(child);
        node->set_right(child);
      }
      return rotate_left(node);
    }
    return node;
  }

  // Lift the left child above `node`. The caller links the returned node in its place.
  TracedNode* rotate_right(TracedNode* node) {
    TracedNode* pivot = node->left();
    node->set_left(pivot->right());  // the keys between the two change sides
    pivot->set_right(node);
    update_height(node);
    update_height(pivot);
    return pivot;
  }

  // Lift the right child above `node`. The caller links the returned node in its place.
  TracedNode* rotate_left(TracedNode* node) {
    TracedNode* pivot = node->right();
    node->set_right(pivot->left());  // the keys between the two change sides
    pivot->set_left(node);
    update_height(node);
    update_height(pivot);
    return pivot;
  }

  // A new leaf. Its subtree is one level tall.
  TracedNode* create(int key) {
    heights_.push_back(1);
    TracedNode* node = nodes_.create(key);
    node->note("h=1");
    return node;
  }

  void update_height(TracedNode* node) {
    int updated = 1 + std::max(height(node->left()), height(node->right()));
    if (updated != heights_[node->id()]) {
      heights_[node->id()] = updated;
      node->note("h=" + std::to_string(updated));
    }
  }

  Tracer& t_;
  TracedNodes nodes_;
  TracedNode* root_ = nullptr;
  std::vector<int> heights_;  // levels in the subtree under each node, by node id
};

void run(const Json& input, Tracer& t) {
  AvlTree tree(t);
  for (const Json& operation : input["operations"].as_array()) {
    const std::string& name = operation[0].as_string();
    int key = static_cast<int>(operation[1].as_int());
    if (name == "insert") {
      tree.insert(key);
    } else if (name == "contains") {
      tree.contains(key);
    }
  }
}

ALGOVIZ_TOPIC("trees/avl-tree", run)

}  // namespace
