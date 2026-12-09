// A priority queue: items wait with a priority, and the one whose priority comes first is the next out.
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// An item and the priority it waits with.
struct Entry {
  int item;
  int priority;
};

// Items, numbered from 0, each waiting with a priority, on a binary heap of fixed capacity.
//
// Slot i of the heap holds priority[i] and, beside it, the item it belongs to, item_at[i].
// position[item] is the slot an item is in, or -1: it is what lets change_priority find an item.
class PriorityQueue {
 public:
  // An empty queue for items 0..item_limit-1. The highest priority is served first, or the lowest.
  PriorityQueue(Tracer& t, int capacity, bool highest_first, int item_limit)
      : t_(t),
        capacity_(capacity),
        highest_first_(highest_first),
        priority_(t.array("priority", std::vector<int>(static_cast<std::size_t>(capacity), 0), "heap")),
        item_at_(static_cast<std::size_t>(capacity), 0),
        position_(t.array("position", std::vector<int>(static_cast<std::size_t>(item_limit), -1))) {
    priority_.range("heap", 0, -1);
    t_.set("size", size_);
  }

  int size() const { return size_; }

  // Add an item that is not in the queue. Refused when the queue is full.
  bool push(int item, int priority) {
    if (size_ == capacity_) {
      t_.note("The queue is full: push refused");
      return false;
    }
    int slot = size_;
    priority_.set(slot, priority);
    item_at_[slot] = item;
    position_.set(item, slot);
    ++size_;
    priority_.range("heap", 0, size_ - 1);
    t_.set("size", size_);
    sift_up(slot);
    return true;
  }

  // The item that would be served next and its priority, or nothing if the queue is empty.
  std::optional<Entry> peek() {
    if (size_ == 0) {
      t_.note("The queue is empty: nothing to peek at");
      return std::nullopt;
    }
    Entry first{item_at_[0], priority_.get(0)};
    t_.set("first", describe(first));
    return first;
  }

  // Remove and return the item that is served next and its priority, or nothing if the queue is empty.
  std::optional<Entry> pop() {
    if (size_ == 0) {
      t_.note("The queue is empty: pop refused");
      return std::nullopt;
    }
    Entry first{item_at_[0], priority_.get(0)};
    t_.set("popped", describe(first));
    int last = size_ - 1;
    if (last > 0) {
      swap(0, last);  // the last leaf takes the root's place
    }
    --size_;
    priority_.range("heap", 0, size_ - 1);
    priority_.set(last, 0);
    position_.set(first.item, -1);
    t_.set("size", size_);
    sift_down(0);
    return first;
  }

  // Give a waiting item a new priority and move it to where it now belongs.
  bool change_priority(int item, int priority) {
    int slot = 0 <= item && item < position_.size() ? position_.get(item) : -1;
    if (slot == -1) {
      t_.note("Item " + std::to_string(item) + " is not in the queue: nothing changes");
      return false;
    }
    int old = priority_.get(slot);
    priority_.set(slot, priority);
    if ((priority > old) == highest_first_) {
      sift_up(slot);  // it is now served sooner than before
    } else {
      sift_down(slot);
    }
    return true;
  }

  // The waiting entries in heap order, untraced.
  std::vector<Entry> to_vector() const {
    std::vector<Entry> entries;
    for (int i = 0; i < size_; ++i) {
      entries.push_back({item_at_[i], priority_.to_vector()[i]});
    }
    return entries;
  }

 private:
  static std::string describe(const Entry& entry) {
    return "item " + std::to_string(entry.item) + ", priority " + std::to_string(entry.priority);
  }

  // Is the priority in slot i served before the one in slot j?
  bool before(int i, int j) {
    if (highest_first_) {
      return priority_.less(j, i);
    }
    return priority_.less(i, j);
  }

  // Exchange two slots: the priorities, the items beside them, and the items' recorded positions.
  void swap(int i, int j) {
    priority_.swap(i, j);
    std::swap(item_at_[i], item_at_[j]);
    position_.set(item_at_[i], i);
    position_.set(item_at_[j], j);
  }

  // Let slot i rise while it is served before its parent.
  void sift_up(int i) {
    while (i > 0) {
      int parent = (i - 1) / 2;
      if (!before(i, parent)) {
        break;
      }
      swap(i, parent);
      i = parent;
    }
  }

  // Let slot i sink until neither child is served before it.
  void sift_down(int i) {
    while (2 * i + 1 < size_) {
      int child = 2 * i + 1;
      if (child + 1 < size_ && before(child + 1, child)) {
        ++child;  // the child that is served first
      }
      if (!before(child, i)) {
        break;
      }
      swap(i, child);
      i = child;
    }
  }

  Tracer& t_;
  int capacity_;
  bool highest_first_;
  int size_ = 0;
  TracedArray priority_;
  std::vector<int> item_at_;
  TracedArray position_;
};

// Merge sorted lists into one: keep the head of every list in a queue and always take the smallest.
std::vector<int> merge_sorted(const std::vector<std::vector<int>>& lists, Tracer& t) {
  int count = static_cast<int>(lists.size());
  std::vector<int> starts;  // where each list begins in the row that shows them end to end
  std::vector<int> row;
  for (const std::vector<int>& values : lists) {
    starts.push_back(static_cast<int>(row.size()));
    row.insert(row.end(), values.begin(), values.end());
  }
  TracedArray source = t.array("lists", row);
  for (int k = 0; k < count; ++k) {
    if (!lists[k].empty()) {
      source.range("list " + std::to_string(k), starts[k], starts[k] + static_cast<int>(lists[k].size()) - 1);
    }
  }
  PriorityQueue queue(t, count, false, count);
  TracedList merged = t.list("merged");
  std::vector<int> taken(lists.size(), 0);  // how many values have been taken from each list
  for (int k = 0; k < count; ++k) {
    if (!lists[k].empty()) {
      int head = source.get(starts[k]);
      source.mark(starts[k], "active");
      queue.push(k, head);
    }
  }
  while (queue.size() > 0) {
    Entry smallest = *queue.pop();
    int k = smallest.item;
    int at = starts[k] + taken[k];  // where the value just taken sits in the row
    source.mark(at, "path");
    merged.append(smallest.priority);
    ++taken[k];
    if (taken[k] < static_cast<int>(lists[k].size())) {
      int head = source.get(at + 1);  // the next head of the same list
      source.mark(at + 1, "active");
      queue.push(k, head);
    }
  }
  return merged.to_vector();
}

void run(const Json& input, Tracer& t) {
  if (input.contains("lists")) {
    std::vector<std::vector<int>> lists;
    for (const Json& values : input["lists"].as_array()) {
      lists.push_back(values.as_int_vector());
    }
    merge_sorted(lists, t);
    return;
  }
  const Json& operations = input["operations"];
  int pushes = 0;
  for (const Json& operation : operations.as_array()) {
    if (operation[0].as_string() == "push") {
      ++pushes;
    }
  }
  PriorityQueue queue(t, static_cast<int>(input["capacity"].as_int()), input["first"].as_string() == "highest", pushes);
  int next_item = 0;  // each push gets the next item number, like a ticket
  for (const Json& operation : operations.as_array()) {
    const std::string& name = operation[0].as_string();
    if (name == "push") {
      queue.push(next_item, static_cast<int>(operation[1].as_int()));
      ++next_item;
    } else if (name == "pop") {
      queue.pop();
    } else if (name == "peek") {
      queue.peek();
    } else if (name == "change_priority") {
      queue.change_priority(static_cast<int>(operation[1].as_int()), static_cast<int>(operation[2].as_int()));
    }
  }
}

ALGOVIZ_TOPIC("trees/priority-queue", run)

}  // namespace
