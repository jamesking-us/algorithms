// A skew heap: a self-adjusting min-heap that merges along right spines and always swaps children.
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// A min-heap of integers as a heap-ordered binary tree, with no balance information at all.
//
// Merge walks down the right spines of the two heaps, as a leftist heap does, but instead of
// checking which side is shorter it swaps the children of every node on the way. A long
// right spine can appear, but merging along it swaps it over to the left, so a run of
// operations costs O(log n) each on average. On screen, each right subtree is cut off while
// it is merged, so the heaps waiting to be merged stand apart.
class SkewHeap {
 public:
  // `name` labels the numbers shown, and `pointer` the tag on the root.
  SkewHeap(Tracer& t, TracedNodes& nodes, std::string name, std::string pointer)
      : t_(t), nodes_(nodes), name_(std::move(name)), pointer_(std::move(pointer)) {}

  // A new key is a heap of one node: merge it in.
  void insert(int key) {
    TracedNode* node = nodes_.create(key);
    root_ = merge(root_, node);
    size_++;
    show();
  }

  // Remove the root, the smallest key, and merge its two subtrees.
  std::optional<int> extract_min() {
    if (root_ == nullptr) {
      t_.note("The heap is empty: nothing to extract");
      return std::nullopt;
    }
    TracedNode* top = root_;
    int key = top->peek();
    t_.set("extracted", key);
    TracedNode* left = top->left();
    TracedNode* right = top->right();
    nodes_.free(top);
    root_ = merge(left, right);
    size_--;
    show();
    return key;
  }

  // Take in every key of another heap, with one merge.
  void unite(SkewHeap& other) {
    t_.note("Merge the two heaps, " + std::to_string(size_) + " and " + std::to_string(other.size_) +
            " keys, along their right spines");
    nodes_.drop(other.pointer_);
    root_ = merge(root_, other.root_);
    size_ += other.size_;
    other.root_ = nullptr;
    other.size_ = 0;
    t_.set("size of " + other.name_, nullptr);
    t_.set("right spine of " + other.name_, nullptr);
    show();
  }

 private:
  // Merge two heaps: the smaller root stays on top, its right subtree merges with the other heap, and the children swap.
  TracedNode* merge(TracedNode* a, TracedNode* b) {
    if (a == nullptr) return b;
    if (b == nullptr) return a;
    t_.enter("merge", {{"a", a->peek()}, {"b", b->peek()}});
    const int a_key = a->value();
    const int b_key = b->value();
    if (b_key < a_key) {
      std::swap(a, b);  // a is the root with the smaller key
    }
    TracedNode* rest = a->right();
    if (rest != nullptr) {
      a->set_right(nullptr);  // cut the right subtree off: it merges with b
    }
    TracedNode* merged = merge(rest, b);
    TracedNode* left = a->left();
    a->set_left(merged);  // swap the children: the merged heap goes on the left,
    if (left != nullptr) {
      a->set_right(left);  // and the old left subtree moves right
    }
    t_.exit();
    return a;
  }

  // Point at the root, and show the size and the length of the right spine.
  void show() {
    nodes_.pointer(pointer_, root_);
    int spine = 0;
    for (TracedNode* node = root_; node != nullptr; node = node->right()) spine++;
    t_.set("size of " + name_, size_);
    t_.set("right spine of " + name_, spine);
  }

  Tracer& t_;
  TracedNodes& nodes_;
  std::string name_;
  std::string pointer_;
  TracedNode* root_ = nullptr;
  int size_ = 0;
};

void run(const Json& input, Tracer& t) {
  TracedNodes nodes = t.nodes("heap", "tree");
  const bool two = input.contains("second");
  SkewHeap heap(t, nodes, two ? "H1" : "H", "root");
  for (const Json& key : input["first"].as_array()) heap.insert(static_cast<int>(key.as_int()));
  SkewHeap other(t, nodes, "H2", "H2");
  if (two) {
    for (const Json& key : input["second"].as_array()) other.insert(static_cast<int>(key.as_int()));
  }
  for (const Json& operation : input["operations"].as_array()) {
    const std::string& name = operation[0].as_string();
    if (name == "insert") {
      heap.insert(static_cast<int>(operation[1].as_int()));
    } else if (name == "extract_min") {
      heap.extract_min();
    } else if (name == "union" && two) {
      heap.unite(other);
    }
  }
}

ALGOVIZ_TOPIC("trees/skew-heap", run)

}  // namespace
