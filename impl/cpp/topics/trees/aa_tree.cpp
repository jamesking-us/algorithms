// An AA tree: a balanced binary search tree that keeps a level in each node and repairs it with skew and split.
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// Keys in a binary search tree that obeys Andersson's level rules.
//
// 1. A leaf has level 1.
// 2. A left child has a level one less than its parent's.
// 3. A right child has the same level as its parent or one less; a right grandchild has a
//    smaller level than its grandparent.
// 4. A node above level 1 has two children.
//
// A right child on its parent's level is a horizontal link: the two nodes together are a
// 3-node of a 2-3 tree. Drawn red, such children make the tree a red-black tree in which
// only right children may be red.
class AATree {
 public:
  explicit AATree(Tracer& t) : t_(t), nodes_(t.nodes("tree", "tree")) {}

  // Add a key as a new leaf, then skew and split every node on the way back up. False if it was there.
  bool insert(int key) {
    const std::size_t count = level_.size();
    TracedNode* top = insert_at(root_, key);
    nodes_.drop("cur");
    if (top != root_) {
      root_ = top;
      nodes_.pointer("root", root_);
    }
    paint(root_, 0);
    return level_.size() > count;
  }

  // Is the key in the tree? The search of any binary search tree; levels play no part.
  bool contains(int key) {
    TracedNode* cur = root_;
    bool found = false;
    while (cur != nullptr && !found) {
      nodes_.pointer("cur", cur);
      const int here = cur->value();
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

 private:
  // An empty place is level 0.
  int level_of(const TracedNode* node) const {
    return node == nullptr ? 0 : level_[static_cast<std::size_t>(node->id())];
  }

  // Insert into the subtree under `node`, and return the node now at the top of that subtree.
  TracedNode* insert_at(TracedNode* node, int key) {
    if (node == nullptr) {
      return create(key);
    }
    nodes_.pointer("cur", node);
    const int here = node->value();
    if (key == here) {
      return node;
    }
    if (key < here) {
      TracedNode* child = insert_at(node->left(), key);
      if (child != node->left()) node->set_left(child);
    } else {
      TracedNode* child = insert_at(node->right(), key);
      if (child != node->right()) node->set_right(child);
    }
    nodes_.pointer("cur", node);
    node = skew(node);
    node = split(node);
    return node;
  }

  // A left child on its parent's level is a horizontal link pointing the wrong way: rotate right.
  TracedNode* skew(TracedNode* node) {
    TracedNode* left = node->left();
    if (left == nullptr || level_of(left) != level_of(node)) {
      return node;
    }
    t_.note("Skew: " + std::to_string(left->peek()) + " is a left child on the level of " +
            std::to_string(node->peek()) + ": rotate right");
    node->set_left(left->right());
    left->set_right(node);
    return left;
  }

  // Two horizontal links in a row make a 4-node: rotate left and lift the middle node a level.
  TracedNode* split(TracedNode* node) {
    TracedNode* right = node->right();
    if (right == nullptr || level_of(right->right()) != level_of(node)) {
      return node;
    }
    t_.note("Split: " + std::to_string(node->peek()) + ", " + std::to_string(right->peek()) + " and " +
            std::to_string(right->right()->peek()) + " are on one level: rotate left and lift " +
            std::to_string(right->peek()));
    node->set_right(right->left());
    right->set_left(node);
    int& level = level_[static_cast<std::size_t>(right->id())];
    level++;
    right->note("L" + std::to_string(level));
    return right;
  }

  // A new leaf, on level 1 like the leaf above it: a horizontal link, so it starts red.
  TracedNode* create(int key) {
    TracedNode* node = nodes_.create(key);
    level_.push_back(1);
    red_.push_back(true);
    node->note("L1");
    node->colour("red");
    return node;
  }

  // Paint red each node on the level of its parent, and black every other, where that has changed.
  void paint(TracedNode* node, int above) {
    if (node == nullptr) return;
    const std::size_t id = static_cast<std::size_t>(node->id());
    const bool red = level_[id] == above;
    if (red != red_[id]) {
      red_[id] = red;
      node->colour(red ? "red" : "black");
    }
    paint(node->left(), level_[id]);
    paint(node->right(), level_[id]);
  }

  Tracer& t_;
  TracedNodes nodes_;
  TracedNode* root_ = nullptr;
  std::vector<int> level_;  // the level of each node, by node id
  std::vector<bool> red_;   // how each node is painted, by node id
};

void run(const Json& input, Tracer& t) {
  AATree tree(t);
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

ALGOVIZ_TOPIC("trees/aa-tree", run)

}  // namespace
