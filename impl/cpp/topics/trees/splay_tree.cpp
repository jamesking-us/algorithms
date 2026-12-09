// A splay tree: a binary search tree that rotates every key it touches up to the root.
#include <algorithm>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// Keys in a binary search tree with no balance information at all.
//
// Every operation ends by splaying: the node it reached is rotated to the root, two levels
// at a time. Keys used recently are therefore near the top, and a long path gets about
// half as long each time it is walked.
class SplayTree {
 public:
  explicit SplayTree(Tracer& t) : t_(t), nodes_(t.nodes("tree", "tree")) {}

  // Is the key in the tree? Either way, the last node on the walk becomes the root.
  bool contains(int key) {
    if (root_ == nullptr) {
      return false;
    }
    std::vector<TracedNode*> path = descend(key);
    bool found = path.back()->peek() == key;
    if (!found) {
      t_.note(std::to_string(key) + " is not in the tree: splay the last node on the way, " +
              std::to_string(path.back()->peek()));
    }
    splay(path, 0);
    return found;
  }

  // Add a key as a leaf and splay it to the root. Returns false if it was already there.
  bool insert(int key) {
    if (root_ == nullptr) {
      root_ = nodes_.create(key);
      nodes_.pointer("root", root_);
      return true;
    }
    std::vector<TracedNode*> path = descend(key);
    TracedNode* last = path.back();
    bool added = last->peek() != key;
    if (added) {
      TracedNode* node = nodes_.create(key);
      if (key < last->peek()) {
        last->set_left(node);
      } else {
        last->set_right(node);
      }
      path.push_back(node);
      nodes_.pointer("cur", node);
    }
    splay(path, 0);
    return added;
  }

  // Splay the key to the root, cut the root out and join its two subtrees. False if it was not there.
  bool remove(int key) {
    if (root_ == nullptr) {
      return false;
    }
    std::vector<TracedNode*> path = descend(key);
    bool found = path.back()->peek() == key;
    if (!found) {
      t_.note(std::to_string(key) + " is not in the tree: splay the last node on the way, " +
              std::to_string(path.back()->peek()));
    }
    splay(path, 0);
    if (!found) {
      return false;
    }
    TracedNode* old = root_;
    if (old->left() == nullptr) {
      t_.note("Remove the root " + std::to_string(key) + ": nothing is smaller, so its right subtree is the whole tree");
      root_ = old->right();
    } else {
      t_.note("Remove the root " + std::to_string(key) +
              ": splay the largest smaller key to the top of the left subtree, then hang the right subtree from it");
      path = {old};
      TracedNode* cur = old->left();
      while (cur != nullptr) {
        nodes_.pointer("cur", cur);
        path.push_back(cur);
        cur = cur->right();
      }
      splay(path, 1);
      TracedNode* top = old->left();  // the largest key on the left: it has no right child
      if (old->right() != nullptr) {
        top->set_right(old->right());
      }
      root_ = top;
    }
    nodes_.pointer("root", root_);
    nodes_.free(old);
    return true;
  }

  // The number of levels in the tree, untraced.
  int height() const {
    int tallest = 0;
    std::vector<std::pair<TracedNode*, int>> stack;
    if (root_ != nullptr) {
      stack.emplace_back(root_, 1);
    }
    while (!stack.empty()) {
      auto [node, level] = stack.back();
      stack.pop_back();
      tallest = std::max(tallest, level);
      for (TracedNode* child : {node->left(), node->right()}) {
        if (child != nullptr) {
          stack.emplace_back(child, level + 1);
        }
      }
    }
    return tallest;
  }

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
  // Walk down towards the key. The path ends at its node, or at the last node before the walk fell off.
  std::vector<TracedNode*> descend(int key) {
    std::vector<TracedNode*> path;
    TracedNode* cur = root_;
    while (cur != nullptr) {
      nodes_.pointer("cur", cur);
      path.push_back(cur);
      int here = cur->value();
      if (key == here) {
        break;
      }
      cur = key < here ? cur->left() : cur->right();
    }
    t_.set("depth", static_cast<int>(path.size()) - 1);
    return path;
  }

  // Rotate the last node of the path up until only the first `keep` nodes of the path are above it.
  void splay(std::vector<TracedNode*>& path, std::size_t keep) {
    TracedNode* node = path.back();
    path.pop_back();
    while (path.size() > keep) {
      TracedNode* parent = path.back();
      path.pop_back();
      if (path.size() == keep) {
        std::string side = parent->left() == node ? "right" : "left";
        t_.note("Zig: " + std::to_string(node->peek()) + " is one level below the top: a single rotation, " + side +
                " at " + std::to_string(parent->peek()));
        rotate_up(node, parent, path.empty() ? nullptr : path.back());
        break;
      }
      TracedNode* grand = path.back();
      path.pop_back();
      TracedNode* above = path.empty() ? nullptr : path.back();
      bool node_is_left = parent->left() == node;
      bool parent_is_left = grand->left() == parent;
      if (node_is_left == parent_is_left) {
        std::string side = node_is_left ? "right" : "left";
        t_.note("Zig-zig: " + std::to_string(node->peek()) + " and its parent " + std::to_string(parent->peek()) +
                " are both " + (node_is_left ? "left" : "right") + " children: rotate " + side + " at " +
                std::to_string(grand->peek()) + ", then " + side + " at " + std::to_string(parent->peek()));
        rotate_up(parent, grand, above);
        rotate_up(node, parent, above);
      } else {
        std::string first = node_is_left ? "right" : "left";
        std::string second = node_is_left ? "left" : "right";
        t_.note("Zig-zag: " + std::to_string(node->peek()) + " is a " + (node_is_left ? "left" : "right") +
                " child and its parent " + std::to_string(parent->peek()) + " a " + (parent_is_left ? "left" : "right") +
                " child: rotate " + first + " at " + std::to_string(parent->peek()) + ", then " + second + " at " +
                std::to_string(grand->peek()));
        rotate_up(node, parent, grand);
        rotate_up(node, grand, above);
      }
    }
    nodes_.drop("cur");
  }

  // Rotate `node` over its parent, then hang it where the parent was: under `above`, or as the root.
  void rotate_up(TracedNode* node, TracedNode* parent, TracedNode* above) {
    if (parent->left() == node) {
      parent->set_left(node->right());  // the keys between the two change sides
      node->set_right(parent);
    } else {
      parent->set_right(node->left());  // the keys between the two change sides
      node->set_left(parent);
    }
    if (above == nullptr) {
      root_ = node;
      nodes_.pointer("root", root_);
    } else if (above->left() == parent) {
      above->set_left(node);
    } else {
      above->set_right(node);
    }
  }

  Tracer& t_;
  TracedNodes nodes_;
  TracedNode* root_ = nullptr;
};

void run(const Json& input, Tracer& t) {
  SplayTree tree(t);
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
    t.set("height", tree.height());
  }
}

ALGOVIZ_TOPIC("trees/splay-tree", run)

}  // namespace
