// An order statistic tree: a binary search tree in which every node knows the size of its subtree, so the k-th smallest key and the rank of a key are each one walk down.
#include <string>
#include <string_view>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// Distinct integer keys in a binary search tree (not rebalanced), each node augmented with its subtree size.
//
// size(node) = size(node.left) + 1 + size(node.right), shown beside each node as s=.
// The keys smaller than a node's key within its subtree are exactly those in its left
// subtree, so size(node.left) says where the node's key stands among them.
class OrderStatisticTree {
 public:
  explicit OrderStatisticTree(Tracer& t) : t_(t), nodes_(t.nodes("tree", "tree")) {
    t.legend("visited", "Counted as smaller");
    t.legend("rejected", "Larger");
  }

  // Add a key as a new leaf, then add one to the size of every node above it. False if it was there.
  bool insert(int key) {
    clear_marks();
    if (root_ == nullptr) {
      root_ = create(key);
      nodes_.pointer("root", root_);
      return true;
    }
    std::vector<TracedNode*> path;
    TracedNode* cur = root_;
    while (cur != nullptr) {
      nodes_.pointer("cur", cur);
      int here = cur->value();
      if (key == here) {
        t_.note(std::to_string(key) + " is already stored: nothing changes");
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
    // Each node on the path now has one more key below it.
    for (auto above = path.rbegin(); above != path.rend(); ++above) {
      nodes_.pointer("cur", *above);
      set_size(*above, size(*above) + 1);
    }
    nodes_.drop("cur");
    return true;
  }

  // The k-th smallest key, counting from 1, or -1 if there are fewer than k keys.
  int select(int k) {
    clear_marks();
    if (k < 1 || k > size(root_)) {
      t_.note("There are " + std::to_string(size(root_)) + " keys: no key is number " + std::to_string(k));
      return -1;
    }
    t_.set("k", k);
    TracedNode* cur = root_;
    while (true) {
      nodes_.pointer("cur", cur);
      int smaller = size(cur->left());  // keys below cur that are smaller than cur's key
      if (k <= smaller) {
        mark(cur, "rejected");  // this key and all to its right are too large
        cur = cur->left();
      } else if (k == smaller + 1) {
        break;
      } else {
        if (cur->left() != nullptr) {
          mark(cur->left(), "visited");
        }
        mark(cur, "visited");
        k -= smaller + 1;  // skip this node and its left subtree
        t_.set("k", k);
        cur = cur->right();
      }
    }
    int key = cur->value();
    mark(cur, "path");
    nodes_.drop("cur");
    return key;
  }

  // The key's position in sorted order, counting from 1: one more than the number of smaller keys stored.
  int rank(int key) {
    clear_marks();
    int smaller = 0;
    t_.set("smaller", smaller);
    bool found = false;
    TracedNode* cur = root_;
    while (cur != nullptr && !found) {
      nodes_.pointer("cur", cur);
      int here = cur->value();
      if (key < here) {
        mark(cur, "rejected");
        cur = cur->left();
      } else {
        if (cur->left() != nullptr) {
          mark(cur->left(), "visited");
        }
        smaller += size(cur->left());  // the whole left subtree is smaller
        if (key == here) {
          mark(cur, "path");
          found = true;
        } else {
          mark(cur, "visited");
          smaller += 1;
          cur = cur->right();
        }
        t_.set("smaller", smaller);
      }
    }
    if (root_ != nullptr) {
      nodes_.drop("cur");
    }
    if (found) {
      t_.note(std::to_string(key) + " is number " + std::to_string(smaller + 1) + " in sorted order");
    } else {
      t_.note(std::to_string(key) + " is not stored. " + std::to_string(smaller) + " keys are smaller, so it would be number " +
              std::to_string(smaller + 1));
    }
    return smaller + 1;
  }

 private:
  int size(const TracedNode* node) const {
    return node == nullptr ? 0 : sizes_[static_cast<std::size_t>(node->id())];
  }

  void set_size(TracedNode* node, int size) {
    sizes_[static_cast<std::size_t>(node->id())] = size;
    node->note("s=" + std::to_string(size));
  }

  TracedNode* create(int key) {
    TracedNode* node = nodes_.create(key);
    sizes_.push_back(1);
    node->note("s=1");
    return node;
  }

  void mark(TracedNode* node, std::string_view state) {
    node->mark(state);
    marked_.push_back(node);
  }

  void clear_marks() {
    for (TracedNode* node : marked_) {
      node->mark("idle");
    }
    marked_.clear();
  }

  Tracer& t_;
  TracedNodes nodes_;
  TracedNode* root_ = nullptr;
  std::vector<int> sizes_;  // the subtree size of each node, by node id
  std::vector<TracedNode*> marked_;  // nodes the last operation marked
};

void run(const Json& input, Tracer& t) {
  OrderStatisticTree tree(t);
  for (const Json& operation : input["operations"].as_array()) {
    const std::string& name = operation[0].as_string();
    int argument = static_cast<int>(operation[1].as_int());
    if (name == "insert") {
      tree.insert(argument);
    } else if (name == "select") {
      tree.select(argument);
    } else if (name == "rank") {
      tree.rank(argument);
    }
  }
}

ALGOVIZ_TOPIC("trees/order-statistic-tree", run)

}  // namespace
