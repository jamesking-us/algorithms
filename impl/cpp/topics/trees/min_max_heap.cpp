// A min-max heap: a binary heap whose levels alternate between min and max, so that both the smallest and the largest value are at hand.
#include <optional>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// Whether items[i] is on a min level: the root's level, then every second level below it.
bool is_min_level(int i) {
  int level = 0;
  while (i > 0) {
    i = (i - 1) / 2;
    ++level;
  }
  return level % 2 == 0;
}

// A min-max heap of integers with a fixed capacity, stored as a binary heap is.
//
// Every value on a min level (depth 0, 2, 4...) is the smallest in its subtree; every value
// on a max level (depth 1, 3, 5...) is the largest in its subtree. So the smallest value is
// the root and the largest is one of the root's two children.
class MinMaxHeap {
 public:
  MinMaxHeap(Tracer& t, int capacity)
      : t_(t), capacity_(capacity), items_(t.array("items", std::vector<int>(static_cast<std::size_t>(capacity), 0), "heap")) {
    items_.range("heap", 0, -1);
    t_.set("size", 0);
  }

  // Add a value in the next free slot and let it rise among the min or the max levels. Refused when full.
  bool insert(int value) {
    if (size_ == capacity_) {
      t_.note("The heap is full: insert refused");
      return false;
    }
    int i = size_;
    items_.set(i, value);
    ++size_;
    items_.range("heap", 0, size_ - 1);
    t_.set("size", size_);
    push_up(i);
    return true;
  }

  // Remove and return the smallest value, the root; nothing if the heap is empty.
  std::optional<int> delete_min() {
    if (size_ == 0) {
      t_.note("The heap is empty: delete_min refused");
      return std::nullopt;
    }
    t_.note("The smallest value is the root");
    return remove_at(0, "min");
  }

  // Remove and return the largest value, the larger child of the root; nothing if the heap is empty.
  std::optional<int> delete_max() {
    if (size_ == 0) {
      t_.note("The heap is empty: delete_max refused");
      return std::nullopt;
    }
    int at = 0;
    if (size_ == 2) {
      at = 1;
    } else if (size_ > 2) {
      at = items_.less(1, 2) ? 2 : 1;
    }
    t_.note(at > 0 ? "The largest value is the larger child of the root" : "One value: it is the largest too");
    return remove_at(at, "max");
  }

  // The values in array order, untraced.
  std::vector<int> to_vector() const {
    const std::vector<int>& all = items_.to_vector();
    return std::vector<int>(all.begin(), all.begin() + size_);
  }

 private:
  // Compare the new value with its parent once to learn which kind of level it belongs to, then climb by grandparents.
  void push_up(int i) {
    if (i == 0) return;
    int parent = (i - 1) / 2;
    if (is_min_level(i)) {
      if (items_.less(parent, i)) {
        t_.note("Larger than its parent, a max node: swap, then climb the max levels by grandparents");
        items_.swap(i, parent);
        push_up_max(parent);
      } else {
        t_.note("Not larger than its parent, a max node: climb the min levels by grandparents");
        push_up_min(i);
      }
    } else {
      if (items_.less(i, parent)) {
        t_.note("Smaller than its parent, a min node: swap, then climb the min levels by grandparents");
        items_.swap(i, parent);
        push_up_min(parent);
      } else {
        t_.note("Not smaller than its parent, a min node: climb the max levels by grandparents");
        push_up_max(i);
      }
    }
  }

  // Rise two levels at a time while smaller than the grandparent.
  void push_up_min(int i) {
    while (i > 2) {
      int grandparent = ((i - 1) / 2 - 1) / 2;
      if (!items_.less(i, grandparent)) break;
      items_.swap(i, grandparent);
      i = grandparent;
    }
  }

  // Rise two levels at a time while larger than the grandparent.
  void push_up_max(int i) {
    while (i > 2) {
      int grandparent = ((i - 1) / 2 - 1) / 2;
      if (!items_.less(grandparent, i)) break;
      items_.swap(i, grandparent);
      i = grandparent;
    }
  }

  // Take items[at] out: the last leaf takes its place and sinks.
  int remove_at(int at, const std::string& which) {
    items_.mark(at, "target");
    int removed = items_.get(at);
    t_.set(which, removed);
    int last = size_ - 1;
    if (at != last) {
      items_.swap(at, last);  // the last leaf takes the removed value's place
    }
    --size_;
    items_.range("heap", 0, size_ - 1);
    items_.set(last, 0);
    items_.mark(at, "idle");
    t_.set("size", size_);
    if (at < size_) {
      push_down(at);
    }
    return removed;
  }

  void push_down(int i) {
    if (is_min_level(i)) {
      push_down_min(i);
    } else {
      push_down_max(i);
    }
  }

  // Sink on the min levels: swap with the smallest child or grandchild while it is smaller.
  void push_down_min(int i) {
    while (2 * i + 1 < size_) {
      int m = extreme_below(i, true);
      if (m > 2 * i + 2) {  // a grandchild
        if (!items_.less(m, i)) break;
        items_.swap(m, i);
        int parent = (m - 1) / 2;
        if (items_.less(parent, m)) {  // it may now be larger than the max level between them
          items_.swap(m, parent);
        }
        i = m;
      } else {  // a child, on a max level: the value has no grandchildren to pass
        if (items_.less(m, i)) {
          items_.swap(m, i);
        }
        break;
      }
    }
  }

  // Sink on the max levels: swap with the largest child or grandchild while it is larger.
  void push_down_max(int i) {
    while (2 * i + 1 < size_) {
      int m = extreme_below(i, false);
      if (m > 2 * i + 2) {  // a grandchild
        if (!items_.less(i, m)) break;
        items_.swap(m, i);
        int parent = (m - 1) / 2;
        if (items_.less(m, parent)) {  // it may now be smaller than the min level between them
          items_.swap(m, parent);
        }
        i = m;
      } else {  // a child, on a min level
        if (items_.less(i, m)) {
          items_.swap(m, i);
        }
        break;
      }
    }
  }

  // The index of the smallest (or largest) of the children and grandchildren of items[i].
  int extreme_below(int i, bool smallest) {
    int first_child = 2 * i + 1;
    const int candidates[] = {first_child + 1, 2 * first_child + 1, 2 * first_child + 2, 2 * first_child + 3,
                              2 * first_child + 4};
    int best = first_child;
    for (int c : candidates) {
      if (c >= size_) break;
      if (smallest ? items_.less(c, best) : items_.less(best, c)) {
        best = c;
      }
    }
    return best;
  }

  Tracer& t_;
  int capacity_;
  int size_ = 0;
  TracedArray items_;
};

void apply(MinMaxHeap& heap, const Json& operation) {
  const std::string& name = operation[0].as_string();
  if (name == "insert") {
    heap.insert(static_cast<int>(operation[1].as_int()));
  } else if (name == "delete_min") {
    heap.delete_min();
  } else if (name == "delete_max") {
    heap.delete_max();
  }
}

void run(const Json& input, Tracer& t) {
  MinMaxHeap heap(t, static_cast<int>(input["capacity"].as_int()));
  for (const Json& operation : input["operations"].as_array()) {
    apply(heap, operation);
  }
}

ALGOVIZ_TOPIC("trees/min-max-heap", run)

}  // namespace
