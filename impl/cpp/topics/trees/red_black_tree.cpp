// A red-black tree: a binary search tree kept balanced by colouring nodes and a few rotations.
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// Keys in a binary search tree that obeys the red-black rules.
//
// 1. Every node is red or black, and the root is black.
// 2. A red node never has a red child.
// 3. Every path from the root down to an empty place passes the same number of black nodes.
class RedBlackTree {
 public:
  explicit RedBlackTree(Tracer& t) : t_(t), nodes_(t.nodes("tree", "tree")) {}

  // Add a key and repair the colours. Returns false if it was already there.
  bool insert(int key) {
    if (root_ == nullptr) {
      root_ = create(key);
      nodes_.pointer("root", root_);
      paint(root_, "black");
      return true;
    }
    // Walk down as in any binary search tree, remembering the path.
    std::vector<TracedNode*> path;
    TracedNode* cur = root_;
    TracedNode* node = nullptr;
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
          node = create(key);
          cur->set_left(node);
          break;
        }
        cur = cur->left();
      } else {
        if (cur->right() == nullptr) {
          node = create(key);
          cur->set_right(node);
          break;
        }
        cur = cur->right();
      }
    }
    nodes_.drop("cur");
    repair(node, path);
    return true;
  }

  // Is the key in the tree? The same search as in any binary search tree; colours play no part.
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

  // An empty place counts as black.
  bool is_red(const TracedNode* node) const { return node != nullptr && red_[static_cast<std::size_t>(node->id())]; }

  TracedNode* root() const { return root_; }

 private:
  static std::string name(const TracedNode* node) { return std::to_string(node->peek()); }

  // `node` is red. While its parent is red too, push the problem up or rotate it away.
  void repair(TracedNode* node, std::vector<TracedNode*>& path) {
    while (!path.empty() && is_red(path.back())) {
      TracedNode* parent = path.back();
      path.pop_back();
      TracedNode* grandparent = path.back();  // exists and is black: a red parent is never the root
      path.pop_back();
      bool on_left = grandparent->left() == parent;
      TracedNode* uncle = on_left ? grandparent->right() : grandparent->left();
      if (is_red(uncle)) {
        t_.note(name(node) + " and its parent " + name(parent) + " are both red, and the uncle " + name(uncle) +
                " is red: recolour and move up");
        paint(parent, "black");
        paint(uncle, "black");
        paint(grandparent, "red");
        node = grandparent;
        continue;
      }
      TracedNode* top = nullptr;
      if (on_left) {
        if (parent->right() == node) {
          t_.note(name(node) + " and its parent " + name(parent) + " are both red, the uncle is black, and " +
                  name(node) + " is on the inside: rotate left at " + name(parent) + " first");
          TracedNode* lifted = rotate_left(parent);
          grandparent->set_left(lifted);
          parent = node;
        }
        t_.note("Rotate right at " + name(grandparent) + " and swap the colours of " + name(parent) + " and " +
                name(grandparent));
        top = rotate_right(grandparent);
      } else {
        if (parent->left() == node) {
          t_.note(name(node) + " and its parent " + name(parent) + " are both red, the uncle is black, and " +
                  name(node) + " is on the inside: rotate right at " + name(parent) + " first");
          TracedNode* lifted = rotate_right(parent);
          grandparent->set_right(lifted);
          parent = node;
        }
        t_.note("Rotate left at " + name(grandparent) + " and swap the colours of " + name(parent) + " and " +
                name(grandparent));
        top = rotate_left(grandparent);
      }
      // A rotation put another node on top of this subtree: tell whoever points to it.
      if (path.empty()) {
        root_ = top;
        nodes_.pointer("root", root_);
      } else if (path.back()->left() == grandparent) {
        path.back()->set_left(top);
      } else {
        path.back()->set_right(top);
      }
      paint(parent, "black");
      paint(grandparent, "red");
      return;
    }
    if (path.empty() && is_red(node)) {
      t_.note(name(node) + " is the root: colour it black");
      paint(node, "black");
    }
  }

  // Lift the left child above `node`. The caller links the returned node in its place.
  TracedNode* rotate_right(TracedNode* node) {
    TracedNode* pivot = node->left();
    node->set_left(pivot->right());  // the keys between the two change sides
    pivot->set_right(node);
    return pivot;
  }

  // Lift the right child above `node`. The caller links the returned node in its place.
  TracedNode* rotate_left(TracedNode* node) {
    TracedNode* pivot = node->right();
    node->set_right(pivot->left());  // the keys between the two change sides
    pivot->set_left(node);
    return pivot;
  }

  // A new leaf. It is red, which leaves the count of black nodes on every path as it was.
  TracedNode* create(int key) {
    red_.push_back(true);
    TracedNode* node = nodes_.create(key);
    node->colour("red");
    return node;
  }

  void paint(TracedNode* node, const std::string& colour) {
    red_[static_cast<std::size_t>(node->id())] = colour == "red";
    node->colour(colour);
  }

  Tracer& t_;
  TracedNodes nodes_;
  TracedNode* root_ = nullptr;
  std::vector<bool> red_;  // the colour of each node, by node id
};

void run(const Json& input, Tracer& t) {
  RedBlackTree tree(t);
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

ALGOVIZ_TOPIC("trees/red-black-tree", run)

}  // namespace
