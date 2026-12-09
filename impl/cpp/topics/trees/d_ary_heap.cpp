// A d-ary min-heap: a complete tree in an array in which every node has up to d children.
#include <algorithm>
#include <optional>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// A min-heap of integers with a fixed capacity. The children of items[i] are items[d*i+1] to items[d*i+d].
//
// The array is the heap. The tree below it draws the same values in the same places, so
// that the shape is visible: node i of the tree always shows items[i].
class DAryHeap {
 public:
  // Start with the given values, in any order, and arrange them as a heap.
  DAryHeap(Tracer& t, int d, int capacity, const std::vector<int>& values)
      : t_(t),
        d_(d),
        capacity_(capacity),
        size_(static_cast<int>(values.size())),
        items_(t.array("items", padded(values, capacity))),
        tree_(t.nodes("tree", "tree")) {
    items_.extent(size_, capacity_);
    items_.range("heap", 0, size_ - 1);
    for (int i = 0; i < size_; i++) {
      grow(i);
    }
    show_size();
    if (size_ > 1) {
      heapify();
    }
  }

  // Add a value in the next free slot and let it rise. Refused when the heap is full.
  bool insert(int value) {
    if (size_ == capacity_) {
      t_.note("The heap is full: insert refused");
      return false;
    }
    items_.set(size_, value);
    grow(size_);
    size_++;
    items_.range("heap", 0, size_ - 1);
    show_size();
    sift_up(size_ - 1);
    return true;
  }

  // Remove and return the smallest value, or nothing if the heap is empty.
  std::optional<int> extract_min() {
    if (size_ == 0) {
      t_.note("The heap is empty: extract_min refused");
      return std::nullopt;
    }
    int smallest = items_.get(0);
    t_.set("extracted", smallest);
    int last = size_ - 1;
    if (last > 0) {
      exchange(0, last);  // the last leaf takes the root's place
    }
    size_--;
    items_.extent(size_, capacity_);
    items_.range("heap", 0, size_ - 1);
    shrink(last);
    show_size();
    sift_down(0);
    return smallest;
  }

 private:
  // The values followed by zeros, one slot for each unit of capacity.
  static std::vector<int> padded(std::vector<int> values, int capacity) {
    values.resize(static_cast<std::size_t>(capacity), 0);
    return values;
  }

  int parent(int i) const { return (i - 1) / d_; }
  int first_child(int i) const { return d_ * i + 1; }

  // Floyd's construction: sift down every parent, from the last one back to the root.
  void heapify() {
    t_.note("Heapify: sift down every parent, from the last one back to the root");
    for (int i = parent(size_ - 1); i >= 0; i--) {
      sift_down(i);
    }
  }

  // Let items[i] rise while it is smaller than its parent.
  void sift_up(int i) {
    while (i > 0) {
      int above = parent(i);
      if (!items_.less(i, above)) {
        break;
      }
      exchange(i, above);
      i = above;
    }
  }

  // Let items[i] sink until none of its children is smaller. Finding the smallest child takes d - 1 comparisons.
  void sift_down(int i) {
    while (first_child(i) < size_) {
      int first = first_child(i);
      int last = std::min(first + d_, size_) - 1;
      items_.range("children", first, last);
      int best = first;
      for (int child = first + 1; child <= last; child++) {
        if (items_.less(child, best)) {
          best = child;
        }
      }
      if (!items_.less(best, i)) {
        break;
      }
      exchange(i, best);
      i = best;
    }
    items_.range("children", 1, 0);
  }

  // Swap two slots of the array, and the two values the tree shows for them.
  void exchange(int i, int j) {
    items_.swap(i, j);
    shown_[static_cast<std::size_t>(i)]->set_value(items_.peek(i));
    shown_[static_cast<std::size_t>(j)]->set_value(items_.peek(j));
  }

  // Draw slot i in the tree, as the last child of its parent.
  void grow(int i) {
    TracedNode* node = tree_.create(items_.peek(i));
    node->note("[" + std::to_string(i) + "]");
    shown_.push_back(node);
    if (i > 0) {
      TracedNode* above = shown_[static_cast<std::size_t>(parent(i))];
      std::vector<TracedNode*> children = above->children();
      children.push_back(node);
      above->set_children(children);
    }
  }

  // Take slot i, the last one, out of the tree.
  void shrink(int i) {
    TracedNode* node = shown_.back();
    shown_.pop_back();
    if (i > 0) {
      TracedNode* above = shown_[static_cast<std::size_t>(parent(i))];
      std::vector<TracedNode*> children = above->children();
      children.pop_back();
      above->set_children(children);
    }
    tree_.free(node);
  }

  // The size, and the number of levels the tree needs for it.
  void show_size() {
    t_.set("size", size_);
    int levels = 0;
    int full = 0;  // how many slots the first `levels` levels hold
    int width = 1;
    while (full < size_) {
      full += width;
      width *= d_;
      levels++;
    }
    t_.set("levels", levels);
  }

  Tracer& t_;
  int d_;
  int capacity_;
  int size_;
  TracedArray items_;
  TracedNodes tree_;
  std::vector<TracedNode*> shown_;
};

void run(const Json& input, Tracer& t) {
  int d = static_cast<int>(input["d"].as_int());
  t.set("d", d);
  DAryHeap heap(t, d, static_cast<int>(input["capacity"].as_int()), input["values"].as_int_vector());
  for (const Json& operation : input["operations"].as_array()) {
    const std::string& name = operation[0].as_string();
    if (name == "insert") {
      heap.insert(static_cast<int>(operation[1].as_int()));
    } else if (name == "extract_min") {
      heap.extract_min();
    }
  }
}

ALGOVIZ_TOPIC("trees/d-ary-heap", run)

}  // namespace
