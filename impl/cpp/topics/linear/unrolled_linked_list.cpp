// Unrolled linked list: a linked list whose nodes each hold a small array of values. A full node
// splits in two when a value is inserted into it; a node less than half full after a deletion borrows
// from or merges with the next one.
#include <algorithm>
#include <string>
#include <tuple>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// A node's values as its note shows them.
std::string spell(const std::vector<int>& values) {
  std::string text;
  for (std::size_t k = 0; k < values.size(); k++) {
    if (k > 0) text += " ";
    text += std::to_string(values[k]);
  }
  return text;
}

// Nodes in a chain, each holding between capacity / 2 and capacity values in order.
//
// Only the last node may hold fewer. A node is drawn as its count, the number of values it holds,
// with the values themselves in its note: the count is what a search reads to skip the node.
class UnrolledLinkedList {
 public:
  UnrolledLinkedList(Tracer& t, int capacity)
      : t_(&t), capacity_(capacity), half_(capacity / 2), nodes_(t.nodes("list", "list")) {}

  int size() const { return size_; }

  // Put `value` in at position `index`, splitting the node first if it is full.
  void insert(int index, int value) {
    t_->set("index", index);
    if (head_ == nullptr) {
      head_ = create({value});
      nodes_.pointer("head", head_);
      size_++;
      return;
    }
    auto [before, node, i] = find(index);
    (void)before;
    if (static_cast<int>(values_of(node).size()) == capacity_) {
      // Full: the upper half of its values moves to a new node after it.
      std::vector<int> full = values_of(node);
      TracedNode* added = create(std::vector<int>(full.begin() + half_, full.end()));
      added->set_next(node->next());
      node->set_next(added);
      store(node, std::vector<int>(full.begin(), full.begin() + half_));
      if (i > half_) {
        node = added;
        i -= half_;
        nodes_.pointer("cur", node);
      }
    }
    std::vector<int> values = values_of(node);
    values.insert(values.begin() + i, value);
    store(node, values);
    size_++;
    nodes_.drop("cur");
  }

  // Take out the value at position `index`. A node left less than half full borrows a value from
  // the next node, or, if that one has none to spare, takes all of its values and frees it.
  int remove(int index) {
    t_->set("index", index);
    auto [before, node, i] = find(index);
    std::vector<int> values = values_of(node);
    int value = values[static_cast<std::size_t>(i)];
    values.erase(values.begin() + i);
    store(node, values);
    size_--;
    TracedNode* following = node->next();
    if (static_cast<int>(values.size()) < half_ && following != nullptr) {
      std::vector<int> more = values_of(following);
      if (static_cast<int>(more.size()) > half_) {
        // Borrow: the next node's first value moves to the end of this one.
        values.push_back(more.front());
        store(node, values);
        store(following, std::vector<int>(more.begin() + 1, more.end()));
      } else {
        // Merge: both fit in one node.
        values.insert(values.end(), more.begin(), more.end());
        store(node, values);
        node->set_next(following->next());
        nodes_.free(following);
      }
    } else if (values.empty()) {
      // The last node is empty: unlink it.
      if (before == nullptr) {
        head_ = nullptr;
        nodes_.pointer("head", nullptr);
      } else {
        before->set_next(nullptr);
      }
      nodes_.free(node);
    }
    nodes_.drop("cur");
    return value;
  }

  // The value at position `index`: skip whole nodes, then look inside one.
  int get(int index) {
    t_->set("index", index);
    auto [before, node, i] = find(index);
    (void)before;
    int value = values_of(node)[static_cast<std::size_t>(i)];
    nodes_.drop("cur");
    return value;
  }

 private:
  std::vector<int>& values_of(TracedNode* node) { return values_[static_cast<std::size_t>(node->id())]; }

  // A new node holding `values`, not yet linked in.
  TracedNode* create(const std::vector<int>& values) {
    TracedNode* node = nodes_.create(static_cast<int>(values.size()));
    values_.push_back(values);
    node->note(spell(values));
    return node;
  }

  // Replace the values `node` holds, and its count.
  void store(TracedNode* node, const std::vector<int>& values) {
    values_of(node) = values;
    node->set_value(static_cast<int>(values.size()));
    node->note(spell(values));
  }

  // The node that holds position `index`, the node before it, and the position inside it.
  //
  // Whole nodes are skipped by their counts: no value in them is read. An index equal to the
  // size finds the end of the last node.
  std::tuple<TracedNode*, TracedNode*, int> find(int index) {
    TracedNode* before = nullptr;
    TracedNode* node = head_;
    nodes_.pointer("cur", node);
    int count = node->value();
    while (index > count || (index == count && node->next() != nullptr)) {
      index -= count;
      before = node;
      node = node->next();
      nodes_.pointer("cur", node);
      t_->set("index", index);
      count = node->value();
    }
    return {before, node, index};
  }

  Tracer* t_;
  int capacity_;
  int half_;  // the fewest values a node other than the last should hold
  TracedNodes nodes_;
  std::vector<std::vector<int>> values_;  // values_[node->id()]: the array the node holds
  TracedNode* head_ = nullptr;
  int size_ = 0;
};

void run(const Json& input, Tracer& t) {
  UnrolledLinkedList items(t, static_cast<int>(input["capacity"].as_int()));
  t.set("size", 0);
  for (const Json& operation : input["operations"].as_array()) {
    const std::string& name = operation[0].as_string();
    if (name == "append") {
      items.insert(items.size(), static_cast<int>(operation[1].as_int()));
    } else if (name == "insert") {
      items.insert(std::min(static_cast<int>(operation[1].as_int()), items.size()), static_cast<int>(operation[2].as_int()));
    } else if (name == "remove") {
      if (operation[1].as_int() < items.size()) {
        items.remove(static_cast<int>(operation[1].as_int()));
      }
    } else if (operation[1].as_int() < items.size()) {
      int position = static_cast<int>(operation[1].as_int());
      int value = items.get(position);
      t.note("Position " + std::to_string(position) + " holds " + std::to_string(value));
    }
    t.set("size", items.size());
  }
}

ALGOVIZ_TOPIC("linear/unrolled-linked-list", run)

}  // namespace
