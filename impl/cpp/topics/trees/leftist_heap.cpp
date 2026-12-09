// A leftist heap: a min-heap as a binary tree whose right spine is kept short, so that two heaps merge quickly.
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// A min-heap of integers as a heap-ordered binary tree that leans to the left.
//
// The null path length of a node, npl, is the number of links on the shortest path from it
// down to an empty place: 0 for a node with an empty side, and -1 for the empty tree itself.
// In a leftist heap no node's left child has a smaller npl than its right child. So the
// right spine is a shortest way down, and it has at most log2(n + 1) nodes. Every operation
// is a merge, and a merge walks down the two right spines only. On screen, each right
// subtree is cut off while it is merged, so the heaps waiting to be merged stand apart.
class LeftistHeap {
 public:
  // `npl` holds the null path length of each node, by node number, shared by heaps that may merge.
  // `name` labels the numbers shown, and `pointer` the tag on the root.
  LeftistHeap(Tracer& t, TracedNodes& nodes, std::vector<int>& npl, std::string name, std::string pointer)
      : t_(t), nodes_(nodes), npl_(npl), name_(std::move(name)), pointer_(std::move(pointer)) {}

  int size() const { return size_; }

  // A new key is a heap of one node: merge it in.
  void insert(int key) {
    TracedNode* node = nodes_.create(key);
    npl_.push_back(0);
    node->note("npl=0");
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
  void unite(LeftistHeap& other) {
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
  int null_path_length(const TracedNode* node) const {
    return node == nullptr ? -1 : npl_[static_cast<std::size_t>(node->id())];
  }

  // Merge two heaps: the smaller root stays on top and its right subtree merges with the other heap.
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
      a->set_right(nullptr);  // cut the right subtree off: it merges with b, and the result hangs here
    }
    TracedNode* merged = merge(rest, b);
    if (null_path_length(a->left()) < null_path_length(merged)) {
      t_.note("Under " + std::to_string(a->peek()) +
              " the merged heap has the larger npl: it goes on the left, and the left child moves right");
      TracedNode* left = a->left();
      a->set_left(merged);
      if (left != nullptr) {
        a->set_right(left);
      }
    } else {
      a->set_right(merged);
    }
    const int npl = null_path_length(a->right()) + 1;
    if (npl != npl_[static_cast<std::size_t>(a->id())]) {
      npl_[static_cast<std::size_t>(a->id())] = npl;
      a->note("npl=" + std::to_string(npl));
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
  std::vector<int>& npl_;
  std::string name_;
  std::string pointer_;
  TracedNode* root_ = nullptr;
  int size_ = 0;
};

void run(const Json& input, Tracer& t) {
  TracedNodes nodes = t.nodes("heap", "tree");
  const bool two = input.contains("second");
  std::vector<int> npl;
  LeftistHeap heap(t, nodes, npl, two ? "H1" : "H", "root");
  for (const Json& key : input["first"].as_array()) heap.insert(static_cast<int>(key.as_int()));
  LeftistHeap other(t, nodes, npl, "H2", "H2");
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

ALGOVIZ_TOPIC("trees/leftist-heap", run)

}  // namespace
