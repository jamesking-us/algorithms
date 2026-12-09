// A singly linked list: nodes that each hold a value and a link to the next node.
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

class SinglyLinkedList {
 public:
  explicit SinglyLinkedList(Tracer& t) : nodes_(t.nodes("list", "list")) {}

  // Add a value at the head. Constant time.
  void push_front(int value) {
    TracedNode* node = nodes_.create(value);
    node->set_next(head_);
    head_ = node;
    nodes_.pointer("head", head_);
    if (tail_ == nullptr) {
      tail_ = node;
      nodes_.pointer("tail", tail_);
    }
  }

  // Add a value at the tail. Constant time, because the list remembers its tail.
  void push_back(int value) {
    TracedNode* node = nodes_.create(value);
    if (tail_ == nullptr) {
      head_ = node;
      nodes_.pointer("head", head_);
    } else {
      tail_->set_next(node);
    }
    tail_ = node;
    nodes_.pointer("tail", tail_);
  }

  // Return the first node holding the value, or nullptr. Walks from the head.
  TracedNode* find(int value) {
    TracedNode* cur = head_;
    nodes_.pointer("cur", cur);
    while (cur != nullptr && cur->value() != value) {
      cur = cur->next();
      nodes_.pointer("cur", cur);
    }
    nodes_.drop("cur");
    return cur;
  }

  // Insert a value just after the first node holding `target`.
  bool insert_after(int target, int value) {
    TracedNode* node = find(target);
    if (node == nullptr) {
      return false;
    }
    TracedNode* fresh = nodes_.create(value);
    fresh->set_next(node->next());  // first, so the rest of the list is never lost
    node->set_next(fresh);
    if (tail_ == node) {
      tail_ = fresh;
      nodes_.pointer("tail", tail_);
    }
    return true;
  }

  // Unlink and release the first node holding the value.
  bool remove(int value) {
    TracedNode* prev = nullptr;
    TracedNode* cur = head_;
    nodes_.pointer("cur", cur);
    while (cur != nullptr && cur->value() != value) {
      prev = cur;
      cur = cur->next();
      nodes_.pointer("prev", prev);
      nodes_.pointer("cur", cur);
    }
    if (cur != nullptr) {
      if (prev == nullptr) {
        head_ = cur->next();
        nodes_.pointer("head", head_);
      } else {
        prev->set_next(cur->next());
      }
      if (tail_ == cur) {
        tail_ = prev;
        nodes_.pointer("tail", tail_);
      }
      nodes_.free(cur);
    }
    nodes_.drop("prev");
    nodes_.drop("cur");
    return cur != nullptr;
  }

  // Reverse the list in place by turning every link around.
  void reverse() {
    TracedNode* prev = nullptr;
    TracedNode* cur = head_;
    tail_ = head_;
    nodes_.pointer("tail", tail_);
    while (cur != nullptr) {
      nodes_.pointer("prev", prev);
      nodes_.pointer("cur", cur);
      TracedNode* following = cur->next();
      cur->set_next(prev);
      prev = cur;
      cur = following;
    }
    head_ = prev;
    nodes_.pointer("head", head_);
    nodes_.drop("prev");
    nodes_.drop("cur");
  }

  // The values from head to tail, untraced.
  std::vector<int> to_vector() const {
    std::vector<int> values;
    for (TracedNode* node = head_; node != nullptr; node = node->next()) {
      values.push_back(node->peek());
    }
    return values;
  }

 private:
  TracedNodes nodes_;
  TracedNode* head_ = nullptr;
  TracedNode* tail_ = nullptr;
};

void apply(SinglyLinkedList& items, const Json& operation) {
  const std::string& name = operation[0].as_string();
  auto arg = [&](int k) { return static_cast<int>(operation[k].as_int()); };
  if (name == "push_front") {
    items.push_front(arg(1));
  } else if (name == "push_back") {
    items.push_back(arg(1));
  } else if (name == "find") {
    items.find(arg(1));
  } else if (name == "insert_after") {
    items.insert_after(arg(1), arg(2));
  } else if (name == "remove") {
    items.remove(arg(1));
  } else if (name == "reverse") {
    items.reverse();
  }
}

void run(const Json& input, Tracer& t) {
  SinglyLinkedList items(t);
  for (const Json& operation : input["operations"].as_array()) {
    apply(items, operation);
  }
}

ALGOVIZ_TOPIC("linear/singly-linked-list", run)

}  // namespace
