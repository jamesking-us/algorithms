// A binary min-heap: a complete binary tree in an array, with the smallest value at the root.
#include <optional>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// A min-heap of integers with a fixed capacity. The children of items[i] are items[2i+1] and items[2i+2].
class BinaryHeap {
 public:
  // Start with the given values, in any order, and arrange them as a heap.
  BinaryHeap(Tracer& t, int capacity, const std::vector<int>& values)
      : t_(t),
        capacity_(capacity),
        size_(static_cast<int>(values.size())),
        items_(t.array("items", padded(values, capacity), "heap")) {
    items_.range("heap", 0, size_ - 1);
    t_.set("size", size_);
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
    ++size_;
    items_.range("heap", 0, size_ - 1);
    t_.set("size", size_);
    sift_up(size_ - 1);
    return true;
  }

  // The smallest value, which stays in the heap, or nothing if the heap is empty.
  std::optional<int> peek() {
    if (size_ == 0) {
      t_.note("The heap is empty: nothing to peek at");
      return std::nullopt;
    }
    return items_.get(0);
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
      items_.swap(0, last);  // the last leaf takes the root's place
    }
    --size_;
    items_.range("heap", 0, size_ - 1);
    items_.set(last, 0);
    t_.set("size", size_);
    sift_down(0);
    return smallest;
  }

  // The values in array order, untraced.
  std::vector<int> to_vector() const {
    return std::vector<int>(items_.to_vector().begin(), items_.to_vector().begin() + size_);
  }

 private:
  // The values followed by zeros, one slot for each unit of capacity.
  static std::vector<int> padded(std::vector<int> values, int capacity) {
    values.resize(static_cast<std::size_t>(capacity), 0);
    return values;
  }

  // Floyd's construction: sift down every parent, from the last one back to the root.
  void heapify() {
    t_.note("Heapify: sift down every parent, from the last one back to the root");
    for (int i = size_ / 2 - 1; i >= 0; --i) {
      sift_down(i);
    }
  }

  // Let items[i] rise while it is smaller than its parent, items[(i-1)/2].
  void sift_up(int i) {
    while (i > 0) {
      int parent = (i - 1) / 2;
      if (!items_.less(i, parent)) {
        break;
      }
      items_.swap(i, parent);
      i = parent;
    }
  }

  // Let items[i] sink until neither child is smaller.
  void sift_down(int i) {
    while (2 * i + 1 < size_) {
      int child = 2 * i + 1;
      if (child + 1 < size_ && items_.less(child + 1, child)) {
        ++child;  // the smaller of the two children
      }
      if (!items_.less(child, i)) {
        break;
      }
      items_.swap(i, child);
      i = child;
    }
  }

  Tracer& t_;
  int capacity_;
  int size_;
  TracedArray items_;
};

void apply(BinaryHeap& heap, const Json& operation) {
  const std::string& name = operation[0].as_string();
  if (name == "insert") {
    heap.insert(static_cast<int>(operation[1].as_int()));
  } else if (name == "extract_min") {
    heap.extract_min();
  } else if (name == "peek") {
    heap.peek();
  }
}

void run(const Json& input, Tracer& t) {
  BinaryHeap heap(t, static_cast<int>(input["capacity"].as_int()), input["values"].as_int_vector());
  for (const Json& operation : input["operations"].as_array()) {
    apply(heap, operation);
  }
}

ALGOVIZ_TOPIC("trees/binary-heap", run)

}  // namespace
