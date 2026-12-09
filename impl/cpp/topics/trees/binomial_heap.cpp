// A binomial heap: a min-heap kept as a list of binomial trees, merged the way binary numbers are added.
#include <algorithm>
#include <memory>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// The number written in base 2.
std::string binary(int n) {
  std::string digits;
  while (n > 0) {
    digits = std::to_string(n % 2) + digits;
    n /= 2;
  }
  return digits.empty() ? "0" : digits;
}

// A min-heap of integers as a forest of binomial trees, at most one of each degree.
//
// The binomial tree B0 is one node; Bk is two copies of B(k-1), the root of one made the first
// child of the root of the other. So Bk has 2^k nodes and its root has k children. A heap of n
// values has a tree Bk exactly when bit k of n is 1. Every tree is heap-ordered: a parent is
// never larger than its children. The roots hang under the heap's head, in increasing degree,
// and each is labelled with its tree's name.
class BinomialHeap {
 public:
  BinomialHeap(Tracer& t, TracedNodes& nodes, const std::string& label)
      : t_(t), nodes_(nodes), label_(label), head_(nodes.create(0, label)) {}

  int size() const { return size_; }
  void grow(int by) { size_ += by; }
  const std::vector<TracedNode*>& roots() const { return roots_; }
  TracedNode* head() const { return head_; }

  void show_size() {
    t_.set("size of " + label_, size_);
    t_.set("in binary", binary(size_));
  }

  // A new value is a heap of one node, B0: add it as binary numbers are added, carrying.
  void insert(int key) {
    TracedNode* node = nodes_.create(key);
    node->note("B0");
    unite({node}, nullptr);
    size_++;
    show_size();
  }

  // The root with the smallest key: the minimum is always a root.
  TracedNode* minimum() {
    TracedNode* best = nullptr;
    int best_key = 0;
    for (TracedNode* root : roots_) {
      const int key = root->value();
      if (best == nullptr || key < best_key) {
        best = root;
        best_key = key;
        nodes_.pointer("min", best);
      }
    }
    return best;
  }

  // Remove the smallest root. Its children, youngest first, form a heap of their own: add it back.
  bool extract_min() {
    if (roots_.empty()) {
      t_.note("The heap is empty: nothing to extract");
      return false;
    }
    TracedNode* best = minimum();
    const int key = best->peek();
    t_.set("extracted", key);
    roots_.erase(std::find(roots_.begin(), roots_.end(), best));
    head_->set_children(roots_);
    // The children of a Bk root are B(k-1), ..., B0: reversed, they are a heap in increasing degree.
    std::vector<TracedNode*> children = best->children();
    std::reverse(children.begin(), children.end());
    TracedNode* rest = nodes_.create(0, "H'");
    best->set_children({});
    rest->set_children(children);
    for (std::size_t k = 0; k < children.size(); k++) children[k]->note("B" + std::to_string(k));
    nodes_.free(best);
    size_--;
    unite(children, rest);
    show_size();
    return true;
  }

  // Take in the trees of another heap: merge the two root lists by degree, then link equal pairs.
  void unite(const std::vector<TracedNode*>& others, TracedNode* other_head) {
    std::vector<TracedNode*> merged;
    std::size_t i = 0;
    std::size_t j = 0;
    while (i < roots_.size() || j < others.size()) {
      if (j == others.size() || (i < roots_.size() && roots_[i]->child_count() <= others[j]->child_count())) {
        merged.push_back(roots_[i++]);
      } else {
        merged.push_back(others[j++]);
      }
    }
    roots_ = merged;
    head_->set_children(roots_);
    if (other_head != nullptr) nodes_.free(other_head);

    // Now each degree occurs at most twice, or three times when a carry arrives. Walk the list,
    // and wherever two neighbours have the same degree, link them into one tree of the next
    // degree: that tree is the carry.
    i = 0;
    while (i + 1 < roots_.size()) {
      TracedNode* x = roots_[i];
      TracedNode* after = roots_[i + 1];
      nodes_.pointer("x", x);
      const int degree = x->child_count();
      if (degree != after->child_count()) {
        i++;  // a single tree of this degree: the bit is 1, no carry
      } else if (i + 2 < roots_.size() && roots_[i + 2]->child_count() == degree) {
        i++;  // three of this degree: keep the first, link the other two
      } else {
        const int x_key = x->value();
        const int after_key = after->value();
        if (x_key <= after_key) {
          link(after, x);
          roots_.erase(roots_.begin() + static_cast<long>(i) + 1);
        } else {
          link(x, after);
          roots_.erase(roots_.begin() + static_cast<long>(i));
        }
        head_->set_children(roots_);
      }
    }
    nodes_.drop("x");
  }

 private:
  // Two trees Bk become one B(k+1): the root with the larger key becomes the first child of the other.
  void link(TracedNode* child, TracedNode* root) {
    const int degree = root->child_count();
    t_.note("Two B" + std::to_string(degree) + " trees: link them into one B" + std::to_string(degree + 1) +
            ", with the smaller key on top");
    std::vector<TracedNode*> children{child};
    for (TracedNode* other : root->children()) children.push_back(other);
    root->set_children(children);
    child->note("");
    root->note("B" + std::to_string(root->child_count()));
  }

  Tracer& t_;
  TracedNodes& nodes_;
  std::string label_;
  TracedNode* head_;
  std::vector<TracedNode*> roots_;
  int size_ = 0;
};

void run(const Json& input, Tracer& t) {
  TracedNodes nodes = t.nodes("heap", "tree");
  const bool two = input.contains("second");
  BinomialHeap heap(t, nodes, two ? "H1" : "H");
  for (const Json& key : input["first"].as_array()) heap.insert(static_cast<int>(key.as_int()));
  std::unique_ptr<BinomialHeap> other;
  if (two) {
    other = std::make_unique<BinomialHeap>(t, nodes, "H2");
    for (const Json& key : input["second"].as_array()) other->insert(static_cast<int>(key.as_int()));
  }
  for (const Json& operation : input["operations"].as_array()) {
    const std::string& name = operation[0].as_string();
    if (name == "insert") {
      heap.insert(static_cast<int>(operation[1].as_int()));
    } else if (name == "extract_min") {
      heap.extract_min();
    } else if (name == "union" && other) {
      t.note("Union: " + std::to_string(other->size()) + " values join " + std::to_string(heap.size()) + ", as " +
             binary(other->size()) + " + " + binary(heap.size()) + " in binary");
      heap.unite(other->roots(), other->head());
      heap.grow(other->size());
      heap.show_size();
    }
  }
}

ALGOVIZ_TOPIC("trees/binomial-heap", run)

}  // namespace
