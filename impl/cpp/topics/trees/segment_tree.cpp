// A segment tree: the sums of a hierarchy of ranges, so that any range can be summed, or a value changed, in O(log n).
#include <algorithm>
#include <string>
#include <string_view>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// Range sums over an array of integers, with point updates.
//
// The tree is stored in an array: the root is tree[0] and the children of tree[i] are
// tree[2i+1] and tree[2i+2]. The last `leaves` cells are the leaves, and leaf k is values[k].
class SegmentTree {
 public:
  SegmentTree(Tracer& t, const std::vector<int>& values)
      : t_(t),
        n_(static_cast<int>(values.size())),
        leaves_(leaves_for(n_)),
        tree_(t.array("tree", std::vector<int>(static_cast<std::size_t>(2 * leaves_ - 1), 0), "heap")),
        values_(t.array("values", values)) {
    build();
  }

  // The sum of values[lo..hi], both ends included.
  int range_sum(int lo, int hi) {
    clear_marks();
    values_.range("query", lo, hi);
    query_shown_ = true;
    int total = sum(0, 0, leaves_ - 1, lo, hi);
    t_.set("sum", total);
    return total;
  }

  // Set values[index] and repair the sums on the path from its leaf up to the root.
  void update(int index, int value) {
    clear_marks();
    if (query_shown_) {
      values_.range("query", 0, -1);
      query_shown_ = false;
    }
    values_.set(index, value);
    int node = leaves_ - 1 + index;
    int width = 1;  // how many values the node stands for
    show_span(index, index);
    mark(node, "active");
    tree_.set(node, value);
    while (node > 0) {
      node = (node - 1) / 2;
      width *= 2;
      int node_lo = index - index % width;
      show_span(node_lo, node_lo + width - 1);
      mark(node, "active");
      int left = tree_.get(2 * node + 1);
      int right = tree_.get(2 * node + 2);
      tree_.set(node, left + right);
    }
  }

  // The values, untraced.
  const std::vector<int>& to_vector() const { return values_.to_vector(); }

 private:
  // The smallest power of two that is at least n, so that all the leaves are on the bottom level.
  static int leaves_for(int n) {
    int leaves = 1;
    while (leaves < n) {
      leaves *= 2;
    }
    return leaves;
  }

  // Copy the values into the leaves, then give every parent the sum of its two children.
  void build() {
    t_.note("Build: copy the values into the leaves");
    int first_leaf = leaves_ - 1;
    for (int k = 0; k < n_; ++k) {
      tree_.set(first_leaf + k, values_.get(k));
    }
    t_.note("Then every parent, from the last one back to the root, gets the sum of its two children");
    for (int node = first_leaf - 1; node >= 0; --node) {
      int left = tree_.get(2 * node + 1);
      int right = tree_.get(2 * node + 2);
      tree_.set(node, left + right);
    }
  }

  // The sum of the part of values[lo..hi] that lies under a node. The node stands for values[node_lo..node_hi].
  int sum(int node, int node_lo, int node_hi, int lo, int hi) {
    show_span(node_lo, node_hi);
    if (hi < node_lo || node_hi < lo) {
      mark(node, "rejected");  // no overlap: nothing under this node is wanted
      return 0;
    }
    if (lo <= node_lo && node_hi <= hi) {
      mark(node, "path");  // entirely inside the query: its sum is used whole
      return tree_.get(node);
    }
    mark(node, "active");  // partly inside: ask both children
    int mid = (node_lo + node_hi) / 2;
    int left = sum(2 * node + 1, node_lo, mid, lo, hi);
    int right = sum(2 * node + 2, mid + 1, node_hi, lo, hi);
    return left + right;
  }

  // Show which of the values a tree node stands for.
  void show_span(int node_lo, int node_hi) { values_.range("node", node_lo, std::min(node_hi, n_ - 1)); }

  void mark(int node, std::string_view state) {
    tree_.mark(node, state);
    marked_.push_back(node);
  }

  // Remove the marks the previous operation left on the tree.
  void clear_marks() {
    for (int node : marked_) {
      tree_.mark(node, "idle");
    }
    marked_.clear();
  }

  Tracer& t_;
  int n_;
  int leaves_;
  TracedArray tree_;
  TracedArray values_;
  std::vector<int> marked_;  // tree nodes the last operation marked
  bool query_shown_ = false;
};

void apply(SegmentTree& tree, const Json& operation) {
  const std::string& name = operation[0].as_string();
  if (name == "range_sum") {
    tree.range_sum(static_cast<int>(operation[1].as_int()), static_cast<int>(operation[2].as_int()));
  } else if (name == "update") {
    tree.update(static_cast<int>(operation[1].as_int()), static_cast<int>(operation[2].as_int()));
  }
}

void run(const Json& input, Tracer& t) {
  SegmentTree tree(t, input["values"].as_int_vector());
  for (const Json& operation : input["operations"].as_array()) {
    apply(tree, operation);
  }
}

ALGOVIZ_TOPIC("trees/segment-tree", run)

}  // namespace
