// A queue: first in, first out. Built on singly linked nodes, it never fills up.
#include <optional>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

class Queue {
 public:
  explicit Queue(Tracer& t) : t_(t), nodes_(t.nodes("list", "list")) {}

  // Add a value at the back. Constant time.
  void enqueue(int value) {
    TracedNode* node = nodes_.create(value);
    if (back_ == nullptr) {
      front_ = node;
      nodes_.pointer("front", front_);
    } else {
      back_->set_next(node);
    }
    back_ = node;
    nodes_.pointer("back", back_);
  }

  // Remove the value at the front and return it, or nothing if the queue is empty.
  std::optional<int> dequeue() {
    TracedNode* node = front_;
    if (node == nullptr) {
      t_.note("The queue is empty: dequeue refused");
      return std::nullopt;
    }
    int value = node->value();
    front_ = node->next();
    nodes_.pointer("front", front_);
    if (front_ == nullptr) {
      back_ = nullptr;
      nodes_.pointer("back", back_);
    }
    nodes_.free(node);
    return value;
  }

  // Return the value at the front without removing it, or nothing if the queue is empty.
  std::optional<int> peek() {
    if (front_ == nullptr) {
      t_.note("The queue is empty: nothing to peek at");
      return std::nullopt;
    }
    return front_->value();
  }

  // The values from front to back, untraced.
  std::vector<int> to_vector() const {
    std::vector<int> values;
    for (TracedNode* node = front_; node != nullptr; node = node->next()) {
      values.push_back(node->peek());
    }
    return values;
  }

 private:
  Tracer& t_;
  TracedNodes nodes_;
  TracedNode* front_ = nullptr;  // the oldest value: the next to leave
  TracedNode* back_ = nullptr;   // the newest value
};

void apply(Queue& queue, const Json& operation) {
  const std::string& name = operation[0].as_string();
  if (name == "enqueue") {
    queue.enqueue(static_cast<int>(operation[1].as_int()));
  } else if (name == "dequeue") {
    queue.dequeue();
  } else if (name == "peek") {
    queue.peek();
  }
}

void run(const Json& input, Tracer& t) {
  Queue queue(t);
  for (const Json& operation : input["operations"].as_array()) {
    apply(queue, operation);
  }
}

ALGOVIZ_TOPIC("linear/queue", run)

}  // namespace
