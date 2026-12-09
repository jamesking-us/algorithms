// A scapegoat tree: a binary search tree that rebuilds a whole subtree, perfectly balanced, when a key lands too deep.
#include <algorithm>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// The largest h with 1.5^h <= size: no key may be deeper than this. Worked in whole numbers, as 3^h <= size * 2^h.
int depth_limit(int size) {
  int h = 0;
  long long threes = 1;
  long long twos = 1;
  while (threes * 3 <= size * twos * 2) {
    threes *= 3;
    twos *= 2;
    h++;
  }
  return h;
}

// Keys in a binary search tree that stores nothing in its nodes but the keys.
//
// With alpha = 2/3, a node is unbalanced when one of its children holds more than 2/3 of
// the keys under it. Inserting walks down as in any search tree. If the new key ends deeper
// than log base 3/2 of the number of keys, some node on the way down must be unbalanced:
// walking back up and counting subtree sizes finds one, the scapegoat, and its whole
// subtree is rebuilt perfectly balanced. Laid out in order, the keys of the subtree fill
// the array below the tree; the middle one becomes the top and each half is rebuilt the
// same way.
class ScapegoatTree {
 public:
  ScapegoatTree(Tracer& t, int capacity)
      : t_(t),
        nodes_(t.nodes("tree", "tree")),
        order_(t.array("keys", std::vector<int>(static_cast<std::size_t>(capacity), 0))),
        capacity_(capacity) {
    order_.extent(0, capacity_);
  }

  // Is the key in the tree? The search of any binary search tree.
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

  // Add a key as a new leaf; if it is too deep, rebuild the subtree of a scapegoat above it. False if it was there.
  bool insert(int key) {
    if (root_ == nullptr) {
      root_ = nodes_.create(key);
      nodes_.pointer("root", root_);
      size_ = 1;
      t_.set("size", size_);
      return true;
    }
    std::vector<TracedNode*> path;
    TracedNode* node = nullptr;
    TracedNode* cur = root_;
    while (node == nullptr) {
      nodes_.pointer("cur", cur);
      const int here = cur->value();
      if (key == here) {
        nodes_.drop("cur");
        return false;
      }
      path.push_back(cur);
      if (key < here) {
        if (cur->left() == nullptr) {
          node = nodes_.create(key);
          cur->set_left(node);
        }
        cur = cur->left();
      } else {
        if (cur->right() == nullptr) {
          node = nodes_.create(key);
          cur->set_right(node);
        }
        cur = cur->right();
      }
    }
    nodes_.drop("cur");
    size_++;
    const int depth = static_cast<int>(path.size());
    const int limit = depth_limit(size_);
    t_.set("size", size_);
    t_.set("depth", depth);
    t_.set("depth limit", limit);
    if (depth > limit) {
      t_.note(std::to_string(key) + " is at depth " + std::to_string(depth) + ", deeper than " +
              std::to_string(limit) + ", the limit for " + std::to_string(size_) + " keys: find a scapegoat");
      find_scapegoat(node, path);
    }
    return true;
  }

 private:
  // Walk up from the new node, counting subtree sizes, to the first node with a child of more than 2/3 of its size.
  void find_scapegoat(TracedNode* node, const std::vector<TracedNode*>& path) {
    TracedNode* child = node;
    int child_size = 1;
    for (int k = static_cast<int>(path.size()) - 1; k >= 0; k--) {
      TracedNode* parent = path[static_cast<std::size_t>(k)];
      TracedNode* sibling = parent->left() == child ? parent->right() : parent->left();
      const int parent_size = child_size + count(sibling) + 1;
      parent->note("n=" + std::to_string(parent_size));
      if (3 * child_size > 2 * parent_size) {
        t_.note(std::to_string(parent->peek()) + " is the scapegoat: " + std::to_string(child_size) + " of the " +
                std::to_string(parent_size) + " keys under it are on one side, more than 2/3");
        parent->mark("pivot");
        TracedNode* above = k > 0 ? path[static_cast<std::size_t>(k) - 1] : nullptr;
        rebuild(parent, above, parent_size);
        for (std::size_t j = static_cast<std::size_t>(k); j < path.size(); j++) path[j]->note("");
        return;
      }
      child = parent;
      child_size = parent_size;
    }
  }

  // The number of keys in a subtree, untraced: a real scapegoat tree counts them by walking it.
  int count(const TracedNode* node) const {
    if (node == nullptr) return 0;
    return 1 + count(node->left()) + count(node->right());
  }

  // Take the subtree under `top` apart into a row of keys in order, then build it again, perfectly balanced.
  void rebuild(TracedNode* top, TracedNode* above, int size) {
    const bool on_left = above != nullptr && above->left() == top;
    if (above != nullptr) {
      if (on_left) {
        above->set_left(nullptr);
      } else {
        above->set_right(nullptr);
      }
    }
    std::vector<TracedNode*> flat;
    flatten(top, flat);
    TracedNode* new_top = build(flat, 0, size - 1);
    order_.range("part", 1, 0);
    top->mark("idle");
    if (above == nullptr) {
      root_ = new_top;
      nodes_.pointer("root", root_);
    } else if (on_left) {
      above->set_left(new_top);
    } else {
      above->set_right(new_top);
    }
    order_.extent(0, capacity_);
  }

  // An in-order walk that writes each key into the array and unlinks its node.
  void flatten(TracedNode* node, std::vector<TracedNode*>& flat) {
    TracedNode* left = node->left();
    TracedNode* right = node->right();
    if (left != nullptr) {
      node->set_left(nullptr);
      flatten(left, flat);
    }
    order_.set(static_cast<int>(flat.size()), node->peek());
    flat.push_back(node);
    if (right != nullptr) {
      node->set_right(nullptr);
      flatten(right, flat);
    }
  }

  // The middle key of flat[lo..hi] on top, and each half built the same way below it.
  TracedNode* build(const std::vector<TracedNode*>& flat, int lo, int hi) {
    if (lo > hi) return nullptr;
    order_.range("part", lo, hi);
    const int mid = (lo + hi) / 2;
    TracedNode* node = flat[static_cast<std::size_t>(mid)];
    TracedNode* left = build(flat, lo, mid - 1);
    if (left != nullptr) node->set_left(left);
    TracedNode* right = build(flat, mid + 1, hi);
    if (right != nullptr) node->set_right(right);
    return node;
  }

  Tracer& t_;
  TracedNodes nodes_;
  TracedArray order_;
  int capacity_;
  TracedNode* root_ = nullptr;
  int size_ = 0;
};

void run(const Json& input, Tracer& t) {
  t.legend("pivot", "Scapegoat");
  int inserts = 0;
  for (const Json& operation : input["operations"].as_array()) {
    if (operation[0].as_string() == "insert") inserts++;
  }
  ScapegoatTree tree(t, std::max(1, inserts));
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

ALGOVIZ_TOPIC("trees/scapegoat-tree", run)

}  // namespace
