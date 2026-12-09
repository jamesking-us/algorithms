// A circular linked list: the last node links back to the first, so the list has no end.
#include <optional>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// A ring of nodes known by its tail. The head is the node after the tail, one step away.
class CircularLinkedList {
 public:
  explicit CircularLinkedList(Tracer& t) : nodes_(t.nodes("ring", "list")) {}

  // Add a value before the head: the new node goes in after the tail.
  void push_front(int value) {
    TracedNode* node = nodes_.create(value);
    if (tail_ == nullptr) {
      node->set_next(node);  // one node alone links to itself
      tail_ = node;
      nodes_.pointer("tail", tail_);
    } else {
      node->set_next(tail_->next());
      tail_->set_next(node);
    }
    size_++;
  }

  // Add a value after the tail: the same two links as push_front, and then the tail moves on to it.
  void push_back(int value) {
    push_front(value);
    tail_ = tail_->next();
    nodes_.pointer("tail", tail_);
  }

  // Make the head the tail. Nothing is relinked: only the tail moves one step.
  void rotate() {
    if (tail_ != nullptr) {
      tail_ = tail_->next();
      nodes_.pointer("tail", tail_);
    }
  }

  // Unlink the node after `prev` and return its value.
  int remove_after(TracedNode* prev) {
    TracedNode* target = prev->next();
    int value = target->value();
    if (target == prev) {
      tail_ = nullptr;
      nodes_.pointer("tail", nullptr);
    } else {
      prev->set_next(target->next());
      if (target == tail_) {
        tail_ = prev;
        nodes_.pointer("tail", tail_);
      }
    }
    nodes_.free(target);
    size_--;
    return value;
  }

  // Remove and return the head's value, or nothing if the ring is empty.
  std::optional<int> pop_front() {
    if (tail_ == nullptr) {
      return std::nullopt;
    }
    return remove_after(tail_);
  }

  // The values from head to tail, untraced.
  std::vector<int> to_vector() const {
    std::vector<int> values;
    if (tail_ != nullptr) {
      const TracedNode* node = tail_->next();
      while (true) {
        values.push_back(node->peek());
        if (node == tail_) {
          break;
        }
        node = node->next();
      }
    }
    return values;
  }

  TracedNode* tail() const { return tail_; }
  int size() const { return size_; }
  TracedNodes& nodes() { return nodes_; }

 private:
  TracedNodes nodes_;
  TracedNode* tail_ = nullptr;
  int size_ = 0;
};

// Count round the ring and remove every `step`-th node until one is left. Returns the survivor's value.
std::optional<int> josephus(CircularLinkedList& ring, int step, TracedList& out) {
  if (ring.tail() == nullptr) {
    return std::nullopt;
  }
  TracedNode* prev = ring.tail();
  while (ring.size() > 1) {
    for (int count = 0; count < step - 1; count++) {
      prev = prev->next();
      ring.nodes().pointer("prev", prev);
    }
    int removed = ring.remove_after(prev);
    out.append(removed);
  }
  ring.nodes().drop("prev");
  return ring.tail()->value();
}

void run(const Json& input, Tracer& t) {
  CircularLinkedList ring(t);
  for (const Json& value : input["values"].as_array()) {
    ring.push_back(static_cast<int>(value.as_int()));
  }
  std::optional<TracedList> out;
  for (const Json& operation : input["operations"].as_array()) {
    const std::string& name = operation[0].as_string();
    if (name == "push_front") {
      ring.push_front(static_cast<int>(operation[1].as_int()));
    } else if (name == "push_back") {
      ring.push_back(static_cast<int>(operation[1].as_int()));
    } else if (name == "rotate") {
      ring.rotate();
    } else if (name == "pop_front") {
      ring.pop_front();
    } else if (name == "josephus") {
      if (!out) {
        out.emplace(t.list("removed"));
      }
      std::optional<int> survivor = josephus(ring, static_cast<int>(operation[1].as_int()), *out);
      if (survivor) {
        t.set("survivor", *survivor);
      }
    }
  }
}

ALGOVIZ_TOPIC("linear/circular-linked-list", run)

}  // namespace
