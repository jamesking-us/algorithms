// A doubly linked list: nodes that each hold a value and links to both neighbours.
#include <optional>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

class DoublyLinkedList {
 public:
  explicit DoublyLinkedList(Tracer& t) : t_(t), nodes_(t.nodes("list", "list")) {}

  // Add a value at the head. Constant time.
  void push_front(int value) {
    TracedNode* node = nodes_.create(value);
    if (head_ == nullptr) {
      tail_ = node;
      nodes_.pointer("tail", tail_);
    } else {
      node->set_next(head_);  // the new node's own link first
      head_->set_prev(node);
    }
    head_ = node;
    nodes_.pointer("head", head_);
  }

  // Add a value at the tail. Constant time.
  void push_back(int value) {
    TracedNode* node = nodes_.create(value);
    if (tail_ == nullptr) {
      head_ = node;
      nodes_.pointer("head", head_);
    } else {
      node->set_prev(tail_);  // the new node's own link first
      tail_->set_next(node);
    }
    tail_ = node;
    nodes_.pointer("tail", tail_);
  }

  // Remove the head and return its value, or nothing if the list is empty. Constant time.
  std::optional<int> pop_front() {
    TracedNode* node = head_;
    if (node == nullptr) {
      t_.note("The list is empty: nothing to pop");
      return std::nullopt;
    }
    int value = node->value();
    unlink(node);
    return value;
  }

  // Remove the tail and return its value, or nothing if the list is empty. Constant time.
  std::optional<int> pop_back() {
    TracedNode* node = tail_;
    if (node == nullptr) {
      t_.note("The list is empty: nothing to pop");
      return std::nullopt;
    }
    int value = node->value();
    unlink(node);
    return value;
  }

  // Walk from the head to the first node holding the value. Leaves `cur` showing.
  TracedNode* find(int value) {
    TracedNode* cur = head_;
    nodes_.pointer("cur", cur);
    while (cur != nullptr && cur->value() != value) {
      cur = cur->next();
      nodes_.pointer("cur", cur);
    }
    return cur;
  }

  // Insert a value just after the first node holding `target`.
  bool insert_after(int target, int value) {
    TracedNode* node = find(target);
    if (node != nullptr) {
      TracedNode* fresh = nodes_.create(value);
      TracedNode* after = node->next();
      fresh->set_prev(node);   // the new node's two links first:
      fresh->set_next(after);  // so far nothing in the list has changed
      node->set_next(fresh);
      if (after == nullptr) {
        tail_ = fresh;
        nodes_.pointer("tail", tail_);
      } else {
        after->set_prev(fresh);
      }
    }
    nodes_.drop("cur");
    return node != nullptr;
  }

  // Unlink and release the first node holding the value.
  bool remove(int value) {
    TracedNode* node = find(value);
    if (node != nullptr) {
      unlink(node);
    }
    nodes_.drop("cur");
    return node != nullptr;
  }

  // Take a node out of the list. It knows both neighbours, so nothing is searched for.
  void unlink(TracedNode* node) {
    TracedNode* before = node->prev();
    TracedNode* after = node->next();
    if (before == nullptr) {
      head_ = after;
      nodes_.pointer("head", head_);
    } else {
      before->set_next(after);
    }
    if (after == nullptr) {
      tail_ = before;
      nodes_.pointer("tail", tail_);
    } else {
      after->set_prev(before);
    }
    nodes_.free(node);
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
  Tracer& t_;
  TracedNodes nodes_;
  TracedNode* head_ = nullptr;
  TracedNode* tail_ = nullptr;
};

void apply(DoublyLinkedList& items, const Json& operation) {
  const std::string& name = operation[0].as_string();
  auto arg = [&](int k) { return static_cast<int>(operation[k].as_int()); };
  if (name == "push_front") {
    items.push_front(arg(1));
  } else if (name == "push_back") {
    items.push_back(arg(1));
  } else if (name == "pop_front") {
    items.pop_front();
  } else if (name == "pop_back") {
    items.pop_back();
  } else if (name == "insert_after") {
    items.insert_after(arg(1), arg(2));
  } else if (name == "remove") {
    items.remove(arg(1));
  }
}

void run(const Json& input, Tracer& t) {
  DoublyLinkedList items(t);
  for (const Json& operation : input["operations"].as_array()) {
    apply(items, operation);
  }
}

ALGOVIZ_TOPIC("linear/doubly-linked-list", run)

}  // namespace
