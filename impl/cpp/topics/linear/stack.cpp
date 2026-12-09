// A stack: last in, first out. Built on an array of fixed capacity.
#include <optional>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

class Stack {
 public:
  Stack(Tracer& t, int capacity) : t_(t), items_(t.array("items", Json(std::vector<int>(capacity, 0)))) {}

  // Put a value on top. Refused when every slot is in use.
  bool push(int value) {
    if (top_ == items_.size() - 1) {
      t_.note("The stack is full: push refused");
      return false;
    }
    ++top_;
    items_.pointer("top", top_);
    items_.set(top_, value);
    items_.range("in use", 0, top_);
    return true;
  }

  // Take the top value off and return it, or nothing if the stack is empty.
  std::optional<int> pop() {
    if (top_ == -1) {
      t_.note("The stack is empty: pop refused");
      return std::nullopt;
    }
    int value = items_.get(top_);
    --top_;  // the value stays in its slot, but the slot is no longer in use
    items_.pointer("top", top_);
    items_.range("in use", 0, top_);
    return value;
  }

  // Return the top value without removing it, or nothing if the stack is empty.
  std::optional<int> peek() {
    if (top_ == -1) {
      t_.note("The stack is empty: nothing to peek at");
      return std::nullopt;
    }
    return items_.get(top_);
  }

  // The values from bottom to top, untraced.
  std::vector<int> to_vector() const {
    const std::vector<int>& values = items_.to_vector();
    return std::vector<int>(values.begin(), values.begin() + (top_ + 1));
  }

 private:
  Tracer& t_;
  TracedArray items_;
  int top_ = -1;  // index of the newest value; -1 when the stack is empty
};

void apply(Stack& stack, const Json& operation) {
  const std::string& name = operation[0].as_string();
  if (name == "push") {
    stack.push(static_cast<int>(operation[1].as_int()));
  } else if (name == "pop") {
    stack.pop();
  } else if (name == "peek") {
    stack.peek();
  }
}

void run(const Json& input, Tracer& t) {
  Stack stack(t, static_cast<int>(input["capacity"].as_int()));
  for (const Json& operation : input["operations"].as_array()) {
    apply(stack, operation);
  }
}

ALGOVIZ_TOPIC("linear/stack", run)

}  // namespace
