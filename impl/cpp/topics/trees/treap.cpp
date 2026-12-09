// A treap: a binary search tree by key that is at the same time a heap by random priority.
#include <algorithm>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

const int kPriorityBound = 100;  // priorities are drawn below this: small enough to read beside a node

// Keys in a binary search tree in which every node also has a random priority.
//
// Two orders hold at once. By key it is a search tree: smaller keys to the left, larger
// to the right. By priority it is a heap: no node has a higher priority than its parent.
// The keys and priorities together fix the shape, whatever order the keys arrive in.
class Treap {
 public:
  Treap(Tracer& t, Prng& prng) : t_(t), prng_(prng), nodes_(t.nodes("tree", "tree")) {}

  // Add a key as a leaf, then rotate it up while it outranks its parent. False if it was there.
  bool insert(int key) {
    if (root_ == nullptr) {
      root_ = create(key);
      nodes_.pointer("root", root_);
      return true;
    }
    // Walk down as in any binary search tree, remembering the path.
    std::vector<TracedNode*> path;
    TracedNode* cur = root_;
    while (cur != nullptr) {
      nodes_.pointer("cur", cur);
      int here = cur->value();
      if (key == here) {
        nodes_.drop("cur");
        return false;
      }
      path.push_back(cur);
      cur = key < here ? cur->left() : cur->right();
    }
    TracedNode* node = create(key);
    if (key < path.back()->peek()) {
      path.back()->set_left(node);
    } else {
      path.back()->set_right(node);
    }
    nodes_.pointer("cur", node);

    // The search-tree order holds. Restore the heap order: a rotation keeps the first and mends the second.
    while (!path.empty() && priority(node) > priority(path.back())) {
      TracedNode* parent = path.back();
      path.pop_back();
      std::string side = parent->left() == node ? "right" : "left";
      t_.note(std::to_string(node->peek()) + " has priority " + std::to_string(priority(node)) + ", higher than " +
              std::to_string(priority(parent)) + " of its parent " + std::to_string(parent->peek()) + ": rotate " +
              side + " at " + std::to_string(parent->peek()));
      rotate_up(node, parent, path.empty() ? nullptr : path.back());
    }
    nodes_.drop("cur");
    return true;
  }

  // Rotate the key's node down until it is a leaf, then cut it off. False if it was not there.
  bool remove(int key) {
    if (root_ == nullptr) {
      return false;
    }
    TracedNode* parent = nullptr;
    TracedNode* node = root_;
    while (node != nullptr) {
      nodes_.pointer("cur", node);
      int here = node->value();
      if (key == here) {
        break;
      }
      parent = node;
      node = key < here ? node->left() : node->right();
    }
    if (node == nullptr) {
      nodes_.drop("cur");
      return false;
    }

    // Each rotation lifts the child with the higher priority, so the heap order holds everywhere else.
    while (node->left() != nullptr || node->right() != nullptr) {
      TracedNode* child = nullptr;
      if (node->right() == nullptr) {
        child = node->left();
        t_.note("Remove " + std::to_string(key) + ": lift " + std::to_string(child->peek()) + ", its only child");
      } else if (node->left() == nullptr) {
        child = node->right();
        t_.note("Remove " + std::to_string(key) + ": lift " + std::to_string(child->peek()) + ", its only child");
      } else {
        child = priority(node->left()) >= priority(node->right()) ? node->left() : node->right();
        t_.note("Remove " + std::to_string(key) + ": lift " + std::to_string(child->peek()) +
                ", the child with the higher priority (" + std::to_string(priority(node->left())) + " on the left, " +
                std::to_string(priority(node->right())) + " on the right)");
      }
      rotate_up(child, node, parent);
      parent = child;
    }
    if (parent == nullptr) {
      root_ = nullptr;
      nodes_.pointer("root", root_);
    } else if (parent->left() == node) {
      parent->set_left(nullptr);
    } else {
      parent->set_right(nullptr);
    }
    nodes_.drop("cur");
    nodes_.free(node);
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

  int priority(const TracedNode* node) const { return priorities_[static_cast<std::size_t>(node->id())]; }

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

  // A new node with the next random priority, shown beside it.
  TracedNode* create(int key) {
    int priority = prng_.next_int(kPriorityBound);
    priorities_.push_back(priority);
    TracedNode* node = nodes_.create(key);
    node->note("p=" + std::to_string(priority));
    return node;
  }

  Tracer& t_;
  Prng& prng_;
  TracedNodes nodes_;
  TracedNode* root_ = nullptr;
  std::vector<int> priorities_;  // the priority of each node, by node id
};

void run(const Json& input, Tracer& t) {
  Prng prng(static_cast<std::uint64_t>(input["seed"].as_int()));
  Treap tree(t, prng);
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

ALGOVIZ_TOPIC("trees/treap", run)

}  // namespace
