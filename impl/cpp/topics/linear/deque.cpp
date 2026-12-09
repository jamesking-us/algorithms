// A deque (double-ended queue): values go in and out at both ends of a circular array.
#include <optional>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

class Deque {
 public:
  Deque(Tracer& t, int capacity)
      : t_(t), capacity_(capacity), items_(t.array("items", Json(std::vector<int>(capacity, 0)))) {
    items_.pointer("front", front_);
    items_.pointer("back", back_);
    t_.set("count", count_);
  }

  // Add a value at the back. Refused when every slot is in use.
  bool push_back(int value) {
    if (count_ == capacity_) {
      t_.note("The deque is full: push refused");
      return false;
    }
    items_.set(back_, value);
    items_.mark(back_, "active");
    back_ = (back_ + 1) % capacity_;
    items_.pointer("back", back_);
    ++count_;
    t_.set("count", count_);
    return true;
  }

  // Add a value at the front. Refused when every slot is in use.
  bool push_front(int value) {
    if (count_ == capacity_) {
      t_.note("The deque is full: push refused");
      return false;
    }
    front_ = (front_ - 1 + capacity_) % capacity_;  // before slot 0 comes the last slot
    items_.pointer("front", front_);
    items_.set(front_, value);
    items_.mark(front_, "active");
    ++count_;
    t_.set("count", count_);
    return true;
  }

  // Remove the first value and return it, or nothing if the deque is empty.
  std::optional<int> pop_front() {
    if (count_ == 0) {
      t_.note("The deque is empty: pop refused");
      return std::nullopt;
    }
    int value = items_.get(front_);
    items_.mark(front_, "idle");
    front_ = (front_ + 1) % capacity_;
    items_.pointer("front", front_);
    --count_;
    t_.set("count", count_);
    return value;
  }

  // Remove the last value and return it, or nothing if the deque is empty.
  std::optional<int> pop_back() {
    if (count_ == 0) {
      t_.note("The deque is empty: pop refused");
      return std::nullopt;
    }
    back_ = (back_ - 1 + capacity_) % capacity_;
    items_.pointer("back", back_);
    int value = items_.get(back_);
    items_.mark(back_, "idle");
    --count_;
    t_.set("count", count_);
    return value;
  }

  // The values from front to back, untraced.
  std::vector<int> to_vector() const {
    std::vector<int> values;
    for (int k = 0; k < count_; ++k) {
      values.push_back(items_.to_vector()[(front_ + k) % capacity_]);
    }
    return values;
  }

 private:
  Tracer& t_;
  int capacity_;
  TracedArray items_;
  int front_ = 0;  // index of the first value
  int back_ = 0;   // index of the slot just past the last value
  int count_ = 0;
};

void apply(Deque& deque, const Json& operation) {
  const std::string& name = operation[0].as_string();
  if (name == "push_front") {
    deque.push_front(static_cast<int>(operation[1].as_int()));
  } else if (name == "push_back") {
    deque.push_back(static_cast<int>(operation[1].as_int()));
  } else if (name == "pop_front") {
    deque.pop_front();
  } else if (name == "pop_back") {
    deque.pop_back();
  }
}

void run(const Json& input, Tracer& t) {
  Deque deque(t, static_cast<int>(input["capacity"].as_int()));
  for (const Json& operation : input["operations"].as_array()) {
    apply(deque, operation);
  }
}

ALGOVIZ_TOPIC("linear/deque", run)

}  // namespace
