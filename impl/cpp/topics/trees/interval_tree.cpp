// An interval tree: a binary search tree of intervals in which every node knows the largest end point below it.
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

const int kLow = 0;  // where a node keeps the two ends of its interval
const int kHigh = 1;

// How an interval is written in captions.
std::string show(int low, int high) { return "[" + std::to_string(low) + ", " + std::to_string(high) + "]"; }

// Closed intervals `[low, high]` of integers, with queries for the ones that overlap a given interval.
//
// The tree is a binary search tree ordered by `low` (and by `high` among equal lows). Each
// node also stores `max`: the largest `high` among the intervals in its subtree. That one
// number lets a query rule out a whole subtree without looking inside it.
//
// Nothing here rebalances the tree: the intervals are expected in an order that keeps it
// shallow. A real one adds `max` to a red-black tree and repairs it in every rotation.
class IntervalTree {
 public:
  explicit IntervalTree(Tracer& t) : t_(t), nodes_(t.nodes("tree", "tree")) {}

  // Add an interval as a leaf and raise `max` on the way back up. False if it was already there.
  bool insert(int low, int high) {
    clear_marks();
    if (root_ == nullptr) {
      root_ = create(low, high);
      nodes_.pointer("root", root_);
      return true;
    }
    // Walk down as in any binary search tree, remembering the path.
    std::vector<TracedNode*> path;
    bool goes_left = false;
    TracedNode* cur = root_;
    while (cur != nullptr) {
      nodes_.pointer("cur", cur);
      int start = cur->key(kLow);
      int end = cur->peek_key(kHigh);
      if (low == start && high == end) {
        nodes_.drop("cur");
        return false;
      }
      path.push_back(cur);
      goes_left = low < start || (low == start && high < end);
      cur = goes_left ? cur->left() : cur->right();
    }
    TracedNode* node = create(low, high);
    if (goes_left) {
      path.back()->set_left(node);
    } else {
      path.back()->set_right(node);
    }
    nodes_.drop("cur");

    // Every node on the path has the new interval below it. Once one already reaches as far, so do all above it.
    while (!path.empty() && max_of(path.back()) < high) {
      TracedNode* above = path.back();
      path.pop_back();
      maxes_[static_cast<std::size_t>(above->id())] = high;
      above->note("max " + std::to_string(high));
    }
    return true;
  }

  // One stored interval that overlaps `[low, high]`, or nullptr. A single walk down the tree.
  TracedNode* find_overlap(int low, int high) {
    clear_marks();
    if (root_ == nullptr) {
      return nullptr;
    }
    t_.set("query", show(low, high));
    TracedNode* cur = root_;
    TracedNode* found = nullptr;
    while (cur != nullptr && found == nullptr) {
      nodes_.pointer("cur", cur);
      int start = cur->key(kLow);
      int end = cur->key(kHigh);
      if (start <= high && low <= end) {
        found = cur;
      } else if (cur->left() != nullptr && max_of(cur->left()) >= low) {
        // Something on the left ends at or after `low`. If even that does not overlap, it starts
        // after `high`, and everything on the right starts later still.
        if (cur->right() != nullptr) {
          t_.note("The left subtree reaches " + std::to_string(max_of(cur->left())) +
                  ", as far as the query: if nothing there overlaps, nothing on the right can, so the right subtree "
                  "is skipped");
          reject(cur->right());
        }
        cur = cur->left();
      } else {
        if (cur->left() != nullptr) {
          t_.note("The left subtree reaches only " + std::to_string(max_of(cur->left())) +
                  ": every interval there ends before " + std::to_string(low) + ", so the whole subtree is skipped");
          reject(cur->left());
        }
        cur = cur->right();
      }
    }
    if (found != nullptr) {
      t_.note(show(found->peek_key(kLow), found->peek_key(kHigh)) + " overlaps " + show(low, high));
      accept(found);
    } else {
      t_.note("The walk fell off the tree: nothing overlaps " + show(low, high));
    }
    nodes_.drop("cur");
    return found;
  }

  // Every stored interval that overlaps `[low, high]`, in increasing order of `low`.
  std::vector<TracedNode*> find_all(int low, int high) {
    clear_marks();
    std::vector<TracedNode*> found;
    if (root_ == nullptr) {
      return found;
    }
    t_.set("query", show(low, high));
    collect(root_, low, high, found);
    nodes_.drop("cur");
    t_.set("overlaps", static_cast<int>(found.size()));
    return found;
  }

  TracedNode* root() const { return root_; }

  int max_of(const TracedNode* node) const { return maxes_[static_cast<std::size_t>(node->id())]; }

  // The intervals in increasing order, untraced.
  std::vector<std::pair<int, int>> to_vector() const {
    std::vector<std::pair<int, int>> intervals;
    std::vector<TracedNode*> stack;
    TracedNode* node = root_;
    while (!stack.empty() || node != nullptr) {
      while (node != nullptr) {
        stack.push_back(node);
        node = node->left();
      }
      node = stack.back();
      stack.pop_back();
      intervals.emplace_back(node->peek_key(kLow), node->peek_key(kHigh));
      node = node->right();
    }
    return intervals;
  }

 private:
  // Add the overlapping intervals of this subtree to `found`, in order, skipping what cannot overlap.
  void collect(TracedNode* node, int low, int high, std::vector<TracedNode*>& found) {
    if (node == nullptr) {
      return;
    }
    if (max_of(node) < low) {
      t_.note("The subtree under " + show(node->peek_key(kLow), node->peek_key(kHigh)) + " reaches only " +
              std::to_string(max_of(node)) + ": every interval in it ends before " + std::to_string(low) +
              ", so it is skipped");
      reject(node);
      return;
    }
    collect(node->left(), low, high, found);
    nodes_.pointer("cur", node);
    int start = node->key(kLow);
    int end = node->key(kHigh);
    if (start <= high && low <= end) {
      accept(node);
      found.push_back(node);
    }
    if (start <= high) {
      collect(node->right(), low, high, found);
    } else if (node->right() != nullptr) {
      t_.note(show(start, end) + " starts after " + std::to_string(high) +
              ", and everything to its right starts later still: the right subtree is skipped");
      reject(node->right());
    }
  }

  // A new leaf holding the two ends of its interval. The largest end point below it is its own.
  TracedNode* create(int low, int high) {
    maxes_.push_back(high);
    TracedNode* node = nodes_.create_keys({low, high});
    node->note("max " + std::to_string(high));
    return node;
  }

  // Mark a node whose interval is part of the answer.
  void accept(TracedNode* node) {
    node->mark("path");
    marked_.push_back(node);
  }

  // Mark the top of a subtree that a query ruled out without entering it.
  void reject(TracedNode* node) {
    node->mark("rejected");
    marked_.push_back(node);
  }

  // Remove the marks the last query left.
  void clear_marks() {
    for (TracedNode* node : marked_) {
      node->mark("idle");
    }
    marked_.clear();
  }

  Tracer& t_;
  TracedNodes nodes_;
  TracedNode* root_ = nullptr;
  std::vector<int> maxes_;  // the largest end point in each node's subtree, by node id
  std::vector<TracedNode*> marked_;  // nodes still marked by the last query
};

void run(const Json& input, Tracer& t) {
  IntervalTree tree(t);
  for (const Json& operation : input["operations"].as_array()) {
    const std::string& name = operation[0].as_string();
    int low = static_cast<int>(operation[1].as_int());
    int high = static_cast<int>(operation[2].as_int());
    if (name == "insert") {
      tree.insert(low, high);
    } else if (name == "find_overlap") {
      tree.find_overlap(low, high);
    } else if (name == "find_all") {
      tree.find_all(low, high);
    }
  }
}

ALGOVIZ_TOPIC("trees/interval-tree", run)

}  // namespace
