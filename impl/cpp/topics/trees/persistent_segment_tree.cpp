// A persistent segment tree: each point update makes a new version by copying one path of nodes, and every old version can still be queried.
#include <string>
#include <string_view>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// Range sums over every version of an array of integers.
//
// A node stands for a stretch values[lo..hi] and holds its sum. Nodes are never changed
// once they are finished. An update copies the nodes on the path from a version's root
// down to the changed leaf, about log n of them; each copy links to one new child and
// to one old child that the two versions share. A version is nothing but its root.
class PersistentSegmentTree {
 public:
  PersistentSegmentTree(Tracer& t, const std::vector<int>& values)
      : t_(t), n_(static_cast<int>(values.size())), values_(t.array("values", values)), nodes_(t.nodes("tree", "tree")) {
    t.legend("frontier", "New copy");
    t.legend("tree", "Shared");
    t.note("Build version 0: each node gets the sum of its stretch, from its two children");
    add_version(build(0, n_ - 1));
    t.note("The values show version 0. A new version writes nothing here: only new nodes");
  }

  // A new version: `version` with values[index] set to `value`. Returns its number.
  int update(int version, int index, int value) {
    clear_marks();
    values_.range("query", 0, -1);
    t_.note("Version " + std::to_string(roots_.size()) + ": version " + std::to_string(version) + " with position " +
            std::to_string(index) + " set to " + std::to_string(value));
    TracedNode* root = update(roots_[static_cast<std::size_t>(version)], 0, n_ - 1, index, value);
    add_version(root);
    return static_cast<int>(roots_.size()) - 1;
  }

  // The sum of values[lo..hi] in the given version, both ends included.
  int range_sum(int version, int lo, int hi) {
    clear_marks();
    values_.range("query", lo, hi);
    t_.note("Sum positions " + std::to_string(lo) + " to " + std::to_string(hi) + " in version " + std::to_string(version) +
            ", starting from its root");
    int total = sum(roots_[static_cast<std::size_t>(version)], 0, n_ - 1, lo, hi);
    t_.set("sum", total);
    return total;
  }

 private:
  // The subtree for values[lo..hi].
  TracedNode* build(int lo, int hi) {
    if (lo == hi) {
      int value = values_.get(lo);
      return nodes_.create(value);
    }
    TracedNode* node = nodes_.create(0);
    int mid = (lo + hi) / 2;
    TracedNode* left = build(lo, mid);
    node->set_left(left);
    TracedNode* right = build(mid + 1, hi);
    node->set_right(right);
    int left_sum = left->value();
    int right_sum = right->value();
    node->set_value(left_sum + right_sum);
    return node;
  }

  // A copy of the old subtree for values[lo..hi] with values[index] changed. Only the path is copied.
  TracedNode* update(TracedNode* old, int lo, int hi, int index, int value) {
    show_span(lo, hi);
    if (lo == hi) {
      TracedNode* leaf = nodes_.create(value);
      mark(leaf, "frontier");
      return leaf;
    }
    int old_sum = old->value();
    TracedNode* copy = nodes_.create(old_sum);  // the same sum for now, and soon the same children but one
    mark(copy, "frontier");
    int mid = (lo + hi) / 2;
    if (index <= mid) {
      TracedNode* shared = old->right();
      copy->set_right(shared);
      mark(shared, "tree");
      TracedNode* changed = update(old->left(), lo, mid, index, value);
      copy->set_left(changed);
    } else {
      TracedNode* shared = old->left();
      copy->set_left(shared);
      mark(shared, "tree");
      TracedNode* changed = update(old->right(), mid + 1, hi, index, value);
      copy->set_right(changed);
    }
    show_span(lo, hi);
    int left_sum = copy->left()->value();
    int right_sum = copy->right()->value();
    copy->set_value(left_sum + right_sum);
    return copy;
  }

  int sum(TracedNode* node, int node_lo, int node_hi, int lo, int hi) {
    show_span(node_lo, node_hi);
    if (hi < node_lo || node_hi < lo) {
      mark(node, "rejected");  // no overlap
      return 0;
    }
    if (lo <= node_lo && node_hi <= hi) {
      mark(node, "path");  // entirely inside: its sum is used whole
      return node->value();
    }
    mark(node, "active");
    int mid = (node_lo + node_hi) / 2;
    int left = sum(node->left(), node_lo, mid, lo, hi);
    int right = sum(node->right(), mid + 1, node_hi, lo, hi);
    return left + right;
  }

  void add_version(TracedNode* root) {
    nodes_.pointer("v" + std::to_string(roots_.size()), root);
    roots_.push_back(root);
  }

  // Show which of the positions a tree node stands for.
  void show_span(int node_lo, int node_hi) { values_.range("node", node_lo, node_hi); }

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
  int n_;
  TracedArray values_;
  TracedNodes nodes_;
  std::vector<TracedNode*> roots_;  // the root of each version
  std::vector<TracedNode*> marked_;  // nodes the last operation marked
};

void run(const Json& input, Tracer& t) {
  PersistentSegmentTree tree(t, input["values"].as_int_vector());
  for (const Json& operation : input["operations"].as_array()) {
    const std::string& name = operation[0].as_string();
    int a = static_cast<int>(operation[1].as_int());
    int b = static_cast<int>(operation[2].as_int());
    int c = static_cast<int>(operation[3].as_int());
    if (name == "update") {
      tree.update(a, b, c);
    } else if (name == "sum") {
      tree.range_sum(a, b, c);
    }
  }
}

ALGOVIZ_TOPIC("trees/persistent-segment-tree", run)

}  // namespace
