// A binary search tree: smaller keys to the left of every node, larger keys to the right.
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

class BinarySearchTree {
 public:
  explicit BinarySearchTree(Tracer& t) : nodes_(t.nodes("tree", "tree")) {}

  // Add a key. Returns false if it was already there.
  bool insert(int key) {
    if (root_ == nullptr) {
      root_ = nodes_.create(key);
      nodes_.pointer("root", root_);
      return true;
    }
    TracedNode* cur = root_;
    while (true) {
      nodes_.pointer("cur", cur);
      int here = cur->value();
      if (key == here) {
        nodes_.drop("cur");
        return false;
      }
      if (key < here) {
        if (cur->left() == nullptr) {
          cur->set_left(nodes_.create(key));
          break;
        }
        cur = cur->left();
      } else {
        if (cur->right() == nullptr) {
          cur->set_right(nodes_.create(key));
          break;
        }
        cur = cur->right();
      }
    }
    nodes_.drop("cur");
    return true;
  }

  // Is the key in the tree? Each comparison discards one whole subtree.
  bool contains(int key) {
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

  // Remove a key. Returns false if it was not there.
  bool remove(int key) {
    TracedNode* parent = nullptr;
    TracedNode* cur = root_;
    while (cur != nullptr) {
      nodes_.pointer("cur", cur);
      int here = cur->value();
      if (key == here) {
        break;
      }
      parent = cur;
      cur = key < here ? cur->left() : cur->right();
    }
    if (cur == nullptr) {
      nodes_.drop("cur");
      return false;
    }

    if (cur->left() != nullptr && cur->right() != nullptr) {
      // Two children: copy up the next larger key, then remove the node it came from.
      parent = cur;
      TracedNode* successor = cur->right();
      nodes_.pointer("successor", successor);
      while (successor->left() != nullptr) {
        parent = successor;
        successor = successor->left();
        nodes_.pointer("successor", successor);
      }
      int moved = successor->value();
      cur->set_value(moved);
      cur = successor;
      nodes_.drop("successor");
      nodes_.pointer("cur", cur);
    }

    // Now cur has at most one child, which takes its place.
    TracedNode* child = cur->left() != nullptr ? cur->left() : cur->right();
    if (parent == nullptr) {
      root_ = child;
      nodes_.pointer("root", root_);
    } else if (parent->left() == cur) {
      parent->set_left(child);
    } else {
      parent->set_right(child);
    }
    nodes_.drop("cur");
    nodes_.free(cur);
    return true;
  }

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
  TracedNodes nodes_;
  TracedNode* root_ = nullptr;
};

void run(const Json& input, Tracer& t) {
  BinarySearchTree tree(t);
  for (const Json& operation : input["operations"].as_array()) {
    const std::string& name = operation[0].as_string();
    int key = static_cast<int>(operation[1].as_int());
    if (name == "insert") {
      tree.insert(key);
    } else if (name == "contains") {
      tree.contains(key);
    } else if (name == "remove") {
      tree.remove(key);
    }
  }
}

ALGOVIZ_TOPIC("trees/binary-search-tree", run)

}  // namespace
