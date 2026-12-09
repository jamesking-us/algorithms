// A segment tree with lazy propagation: add a number to every value in a range, or sum any range, in O(log n).
#include <string>
#include <string_view>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// Range sums over an array of integers, with range additions.
//
// Each node stands for a stretch values[lo..hi] and holds its sum. A node above the leaves
// may also hold a pending addition, its tag (shown beside it): an amount already added to
// every value of the stretch, and so to the node's sum, but not yet to the sums below it.
// Before anything goes below a tagged node, the tag is pushed down to its two children.
class LazySegmentTree {
 public:
  LazySegmentTree(Tracer& t, const std::vector<int>& values)
      : t_(t), n_(static_cast<int>(values.size())), values_(t.array("values", values)), nodes_(t.nodes("tree", "tree")) {
    t.note("Build: each node gets the sum of its stretch, from its two children");
    root_ = build(0, n_ - 1);
    nodes_.pointer("root", root_);
    t.note("From here on, values keeps the starting values: additions are recorded only in the tree");
  }

  // Add delta to every one of values[lo..hi].
  void range_add(int lo, int hi, int delta) {
    start(lo, hi);
    t_.note("Add " + std::to_string(delta) + " to every value from " + std::to_string(lo) + " to " + std::to_string(hi));
    add(root_, 0, n_ - 1, lo, hi, delta);
  }

  // The sum of values[lo..hi], both ends included, with every addition so far.
  int range_sum(int lo, int hi) {
    start(lo, hi);
    int total = sum(root_, 0, n_ - 1, lo, hi);
    t_.set("sum", total);
    return total;
  }

 private:
  // The subtree for values[lo..hi].
  TracedNode* build(int lo, int hi) {
    if (lo == hi) {
      int value = values_.get(lo);
      return create(value);
    }
    TracedNode* node = create(0);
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

  void add(TracedNode* node, int node_lo, int node_hi, int lo, int hi, int delta) {
    show_span(node_lo, node_hi);
    if (hi < node_lo || node_hi < lo) {
      mark(node, "rejected");  // no overlap: nothing here changes
      return;
    }
    if (lo <= node_lo && node_hi <= hi) {
      mark(node, "path");  // entirely inside: change the sum, leave a tag for the children, stop
      apply(node, node_lo, node_hi, delta);
      return;
    }
    mark(node, "active");  // partly inside: the children must be right before they are changed
    push_down(node, node_lo, node_hi);
    int mid = (node_lo + node_hi) / 2;
    add(node->left(), node_lo, mid, lo, hi, delta);
    add(node->right(), mid + 1, node_hi, lo, hi, delta);
    int left_sum = node->left()->value();
    int right_sum = node->right()->value();
    node->set_value(left_sum + right_sum);
  }

  int sum(TracedNode* node, int node_lo, int node_hi, int lo, int hi) {
    show_span(node_lo, node_hi);
    if (hi < node_lo || node_hi < lo) {
      mark(node, "rejected");
      return 0;
    }
    if (lo <= node_lo && node_hi <= hi) {
      mark(node, "path");  // its sum already includes its own tag and every tag above it
      return node->value();
    }
    mark(node, "active");
    push_down(node, node_lo, node_hi);
    int mid = (node_lo + node_hi) / 2;
    int left = sum(node->left(), node_lo, mid, lo, hi);
    int right = sum(node->right(), mid + 1, node_hi, lo, hi);
    return left + right;
  }

  // Add delta to every value under the node: its sum grows by delta per value, and the children are owed delta.
  void apply(TracedNode* node, int node_lo, int node_hi, int delta) {
    int old = node->value();
    node->set_value(old + delta * (node_hi - node_lo + 1));
    if (node_lo < node_hi) {
      set_pending(node, pending_[static_cast<std::size_t>(node->id())] + delta);
    }
  }

  // Hand the node's tag to its two children, so that their sums are right.
  void push_down(TracedNode* node, int node_lo, int node_hi) {
    int tag = pending_[static_cast<std::size_t>(node->id())];
    if (tag == 0) {
      return;
    }
    t_.note("Push the tag " + tag_text(tag) + " down to both children before going below");
    int mid = (node_lo + node_hi) / 2;
    apply(node->left(), node_lo, mid, tag);
    apply(node->right(), mid + 1, node_hi, tag);
    set_pending(node, 0);
  }

  void set_pending(TracedNode* node, int tag) {
    pending_[static_cast<std::size_t>(node->id())] = tag;
    node->note(tag_text(tag));
  }

  // +3 or -2, or nothing for no tag.
  static std::string tag_text(int tag) {
    if (tag == 0) {
      return "";
    }
    return tag > 0 ? "+" + std::to_string(tag) : std::to_string(tag);
  }

  TracedNode* create(int value) {
    pending_.push_back(0);
    return nodes_.create(value);
  }

  // Clear the previous operation's marks and show the new range.
  void start(int lo, int hi) {
    for (TracedNode* node : marked_) {
      node->mark("idle");
    }
    marked_.clear();
    values_.range("query", lo, hi);
  }

  // Show which of the values a tree node stands for.
  void show_span(int node_lo, int node_hi) { values_.range("node", node_lo, node_hi); }

  void mark(TracedNode* node, std::string_view state) {
    node->mark(state);
    marked_.push_back(node);
  }

  Tracer& t_;
  int n_;
  TracedArray values_;
  TracedNodes nodes_;
  TracedNode* root_ = nullptr;
  std::vector<int> pending_;  // the tag of each node, by node id
  std::vector<TracedNode*> marked_;  // nodes the last operation marked
};

void run(const Json& input, Tracer& t) {
  LazySegmentTree tree(t, input["values"].as_int_vector());
  for (const Json& operation : input["operations"].as_array()) {
    const std::string& name = operation[0].as_string();
    int lo = static_cast<int>(operation[1].as_int());
    int hi = static_cast<int>(operation[2].as_int());
    if (name == "add") {
      tree.range_add(lo, hi, static_cast<int>(operation[3].as_int()));
    } else if (name == "sum") {
      tree.range_sum(lo, hi);
    }
  }
}

ALGOVIZ_TOPIC("trees/lazy-segment-tree", run)

}  // namespace
