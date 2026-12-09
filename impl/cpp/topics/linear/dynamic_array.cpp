// Dynamic array: an array that grows by moving into a larger block when its block is full.
#include <algorithm>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// Values in one contiguous block of memory, with spare slots at the end for values still to come.
class DynamicArray {
 public:
  // `factor` multiplies the capacity when the block is full; 0 adds `add` slots instead.
  // `shrink_at` halves the block when only one slot in that many is used; 0 never shrinks.
  DynamicArray(Tracer& t, int capacity, int factor, int add, int shrink_at, int largest)
      : t_(&t), capacity_(capacity), factor_(factor), add_(add), shrink_at_(shrink_at) {
    // Two regions of memory. The values live in one of them; a move copies them to the other.
    blocks_.push_back(t.array("block A", std::vector<int>(static_cast<std::size_t>(largest), 0)));
    blocks_.push_back(t.array("block B", std::vector<int>(static_cast<std::size_t>(largest), 0)));
    blocks_[0].extent(0, capacity);
    blocks_[1].extent(0, 0);
  }

  // Add a value at the end. Usually one write; now and then a move first.
  void append(int value) {
    if (size_ == capacity_) {
      t_->note("The block is full: " + std::to_string(size_) + " of " + std::to_string(capacity_) + " slots");
      move(factor_ > 0 ? capacity_ * factor_ : capacity_ + add_);
    }
    blocks_[current_].set(size_, value);
    size_++;
    t_->set("size", size_);
  }

  // Remove and return the last value.
  int pop() {
    TracedArray& block = blocks_[current_];
    size_--;
    int value = block.get(size_);
    block.extent(size_, capacity_);
    t_->set("size", size_);
    if (shrink_at_ > 0 && capacity_ > 1 && size_ * shrink_at_ <= capacity_) {
      t_->note("Only " + std::to_string(size_) + " of " + std::to_string(capacity_) +
               " slots are used: move to a smaller block");
      move(capacity_ / 2);
    }
    return value;
  }

  // The value at position `i`: one read, wherever `i` is.
  int get(int i) { return blocks_[current_].get(i); }

  int size() const { return size_; }

  // The values in order, untraced.
  std::vector<int> to_vector() const {
    std::vector<int> values;
    for (int i = 0; i < size_; i++) {
      values.push_back(blocks_[current_].peek(i));
    }
    return values;
  }

 private:
  // Allocate a block with the new capacity, copy every value across, and free the old block.
  void move(int capacity) {
    TracedArray& old_block = blocks_[current_];
    TracedArray& new_block = blocks_[1 - current_];
    new_block.extent(0, capacity);
    for (int i = 0; i < size_; i++) {
      int value = old_block.get(i);
      new_block.set(i, value);
    }
    copies_ += size_;
    old_block.extent(0, 0);
    current_ = 1 - current_;
    capacity_ = capacity;
    t_->set("capacity", capacity);
    t_->set("copies", copies_);
  }

  Tracer* t_;
  std::vector<TracedArray> blocks_;
  int current_ = 0;
  int size_ = 0;
  int capacity_;
  int factor_;
  int add_;
  int shrink_at_;
  int copies_ = 0;
};

// The largest block the operations will need, found by counting without storing anything.
int largest_capacity(const Json& operations, int capacity, int factor, int add, int shrink_at) {
  int size = 0;
  int largest = capacity;
  for (const Json& operation : operations.as_array()) {
    const std::string& name = operation[0].as_string();
    if (name == "append") {
      if (size == capacity) {
        capacity = factor > 0 ? capacity * factor : capacity + add;
        largest = std::max(largest, capacity);
      }
      size++;
    } else if (name == "pop" && size > 0) {
      size--;
      if (shrink_at > 0 && capacity > 1 && size * shrink_at <= capacity) {
        capacity /= 2;
      }
    }
  }
  return largest;
}

void run(const Json& input, Tracer& t) {
  int capacity = static_cast<int>(input["capacity"].as_int());
  int factor = static_cast<int>(input["factor"].as_int());
  int add = static_cast<int>(input["add"].as_int());
  int shrink_at = static_cast<int>(input["shrink_at"].as_int());
  int largest = largest_capacity(input["operations"], capacity, factor, add, shrink_at);
  DynamicArray items(t, capacity, factor, add, shrink_at, largest);
  t.set("size", 0);
  t.set("capacity", capacity);
  t.set("copies", 0);
  for (const Json& operation : input["operations"].as_array()) {
    const std::string& name = operation[0].as_string();
    if (name == "append") {
      items.append(static_cast<int>(operation[1].as_int()));
    } else if (name == "pop") {
      if (items.size() > 0) {
        items.pop();
      }
    } else {
      int i = static_cast<int>(operation[1].as_int());
      if (i < items.size()) {
        items.get(i);
      }
    }
  }
}

ALGOVIZ_TOPIC("linear/dynamic-array", run)

}  // namespace
