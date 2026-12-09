// A static array: a block of slots of fixed capacity, of which the first `size` hold values.
#include <optional>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// The values followed by zeros, one entry per slot.
std::vector<int> padded(std::vector<int> values, int capacity) {
  values.resize(static_cast<std::size_t>(capacity), 0);
  return values;
}

class StaticArray {
 public:
  StaticArray(Tracer& t, int capacity, const std::vector<int>& values)
      : t_(t), items_(t.array("items", Json(padded(values, capacity)))), size_(static_cast<int>(values.size())) {
    items_.range("in use", 0, size_ - 1);
    t_.set("size", size_);
  }

  // Return the value at an index, or nothing if no value is there. One step, wherever it is.
  std::optional<int> get(int index) {
    if (index < 0 || index >= size_) {
      t_.note("Index " + std::to_string(index) + " is out of range: get refused");
      return std::nullopt;
    }
    return items_.get(index);
  }

  // Insert a value at an index. Every value from there on moves one slot right.
  bool insert(int index, int value) {
    if (size_ == items_.size()) {
      t_.note("The array is full: insert refused");
      return false;
    }
    if (index < 0 || index > size_) {
      t_.note("Index " + std::to_string(index) + " is out of range: insert refused");
      return false;
    }
    items_.pointer("index", index);
    for (int i = size_; i > index; --i) {  // from the right, so nothing is overwritten
      int moved = items_.get(i - 1);
      items_.set(i, moved);
    }
    items_.set(index, value);
    ++size_;
    items_.range("in use", 0, size_ - 1);
    t_.set("size", size_);
    items_.pointer("index", -1);
    return true;
  }

  // Remove the value at an index and return it. Every value after it moves one slot left.
  std::optional<int> remove(int index) {
    if (index < 0 || index >= size_) {
      t_.note("Index " + std::to_string(index) + " is out of range: remove refused");
      return std::nullopt;
    }
    items_.pointer("index", index);
    int removed = items_.get(index);
    for (int i = index; i < size_ - 1; ++i) {
      int moved = items_.get(i + 1);
      items_.set(i, moved);
    }
    --size_;  // the last slot keeps its old value, but it is no longer in use
    items_.range("in use", 0, size_ - 1);
    t_.set("size", size_);
    items_.pointer("index", -1);
    return removed;
  }

  // The values in use, in order, untraced.
  std::vector<int> to_vector() const {
    const std::vector<int>& values = items_.to_vector();
    return std::vector<int>(values.begin(), values.begin() + size_);
  }

 private:
  Tracer& t_;
  TracedArray items_;
  int size_;
};

void apply(StaticArray& array, const Json& operation) {
  const std::string& name = operation[0].as_string();
  auto arg = [&](int k) { return static_cast<int>(operation[k].as_int()); };
  if (name == "get") {
    array.get(arg(1));
  } else if (name == "insert") {
    array.insert(arg(1), arg(2));
  } else if (name == "remove") {
    array.remove(arg(1));
  }
}

void run(const Json& input, Tracer& t) {
  StaticArray array(t, static_cast<int>(input["capacity"].as_int()), input["values"].as_int_vector());
  for (const Json& operation : input["operations"].as_array()) {
    apply(array, operation);
  }
}

ALGOVIZ_TOPIC("linear/static-array", run)

}  // namespace
