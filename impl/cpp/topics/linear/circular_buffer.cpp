// A circular buffer: a queue in a fixed array whose two ends wrap around to the start.
#include <optional>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

class CircularBuffer {
 public:
  CircularBuffer(Tracer& t, int capacity)
      : t_(t), capacity_(capacity), items_(t.array("items", Json(std::vector<int>(capacity, 0)))) {
    items_.pointer("head", head_);
    items_.pointer("tail", tail_);
    t_.set("count", count_);
  }

  // Store a value at the tail. Refused when every slot is in use.
  bool enqueue(int value) {
    if (count_ == capacity_) {
      t_.note("The buffer is full: enqueue refused");
      return false;
    }
    items_.set(tail_, value);
    items_.mark(tail_, "active");
    tail_ = (tail_ + 1) % capacity_;  // past the last slot comes slot 0
    items_.pointer("tail", tail_);
    ++count_;
    t_.set("count", count_);
    return true;
  }

  // Take the oldest value from the head and return it, or nothing if the buffer is empty.
  std::optional<int> dequeue() {
    if (count_ == 0) {
      t_.note("The buffer is empty: dequeue refused");
      return std::nullopt;
    }
    int value = items_.get(head_);
    items_.mark(head_, "idle");
    head_ = (head_ + 1) % capacity_;
    items_.pointer("head", head_);
    --count_;
    t_.set("count", count_);
    return value;
  }

  // The values from oldest to newest, untraced.
  std::vector<int> to_vector() const {
    std::vector<int> values;
    for (int k = 0; k < count_; ++k) {
      values.push_back(items_.to_vector()[(head_ + k) % capacity_]);
    }
    return values;
  }

 private:
  Tracer& t_;
  int capacity_;
  TracedArray items_;
  int head_ = 0;  // index of the oldest value: the next to leave
  int tail_ = 0;  // index of the slot the next value goes into
  int count_ = 0;
};

void apply(CircularBuffer& buffer, const Json& operation) {
  const std::string& name = operation[0].as_string();
  if (name == "enqueue") {
    buffer.enqueue(static_cast<int>(operation[1].as_int()));
  } else if (name == "dequeue") {
    buffer.dequeue();
  }
}

void run(const Json& input, Tracer& t) {
  CircularBuffer buffer(t, static_cast<int>(input["capacity"].as_int()));
  for (const Json& operation : input["operations"].as_array()) {
    apply(buffer, operation);
  }
}

ALGOVIZ_TOPIC("linear/circular-buffer", run)

}  // namespace
