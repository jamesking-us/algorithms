// A persistent linked list: an update never changes a node. It copies the nodes from the head
// down to the change and shares everything after it, so every earlier version stays intact.
#include <optional>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

const char* const kRest = "rest";  // the link from a node to the rest of its list

// How many nodes come before position `index`, and so must be copied.
std::string copying(int index) {
  if (index == 0) {
    return "no node before it, so nothing to copy";
  }
  if (index == 1) {
    return "copy the node before it";
  }
  return "copy the " + std::to_string(index) + " nodes before it";
}

// Every version of a list of integers. A version is nothing but the node it starts at.
//
// Nodes are never changed once they are linked into a version. Setting, inserting or removing
// at position i copies the i nodes before it and links the last copy to nodes that are
// already there, which the new version then shares with the old one.
class PersistentList {
 public:
  PersistentList(Tracer& t, const std::vector<int>& values) : t_(&t), nodes_(t.nodes("versions", "tree")) {
    t.legend("frontier", "New copy");
    t.legend("tree", "Shared");
    TracedNode* head = nullptr;
    for (auto value = values.rbegin(); value != values.rend(); ++value) {  // build from the back
      TracedNode* node = nodes_.create(*value);
      if (head != nullptr) {
        node->set_child(kRest, head);
      }
      head = node;
    }
    add_version(head);
  }

  // The number of versions.
  int count() const { return static_cast<int>(heads_.size()); }

  // The number of nodes in a version, untraced.
  int length(int version) const {
    int length = 0;
    for (const TracedNode* node = head(version); node != nullptr; node = node->child(kRest)) {
      length++;
    }
    return length;
  }

  // A new version with position `index` holding `value`. Returns its number, or -1.
  int set(int version, int index, int value) {
    if (index >= length(version)) {
      t_->note("v" + std::to_string(version) + " has no position " + std::to_string(index));
      return -1;
    }
    t_->note("Set position " + std::to_string(index) + " of v" + std::to_string(version) + " to " +
             std::to_string(value) + ": " + copying(index));
    Prefix prefix = copy_prefix(version, index);
    TracedNode* fresh = nodes_.create(value);
    mark(fresh, "frontier");
    if (prefix.last == nullptr) {
      prefix.first = fresh;
    } else {
      prefix.last->set_child(kRest, fresh);
    }
    return add_version(join(prefix.first, fresh, prefix.old->child(kRest)));
  }

  // A new version with `value` inserted before position `index`. Returns its number, or -1.
  int insert(int version, int index, int value) {
    if (index > length(version)) {
      t_->note("v" + std::to_string(version) + " has no position " + std::to_string(index));
      return -1;
    }
    t_->note("Insert " + std::to_string(value) + " at position " + std::to_string(index) + " of v" +
             std::to_string(version) + ": " + copying(index));
    Prefix prefix = copy_prefix(version, index);
    TracedNode* fresh = nodes_.create(value);
    mark(fresh, "frontier");
    if (prefix.last == nullptr) {
      prefix.first = fresh;
    } else {
      prefix.last->set_child(kRest, fresh);
    }
    return add_version(join(prefix.first, fresh, prefix.old));
  }

  // A new version without position `index`. Returns its number, or -1.
  int remove(int version, int index) {
    if (index >= length(version)) {
      t_->note("v" + std::to_string(version) + " has no position " + std::to_string(index));
      return -1;
    }
    t_->note("Remove position " + std::to_string(index) + " of v" + std::to_string(version) + ": " + copying(index));
    Prefix prefix = copy_prefix(version, index);
    return add_version(join(prefix.first, prefix.last, prefix.old->child(kRest)));
  }

  // The value at position `index` of a version: a walk from that version's first node.
  std::optional<int> get(int version, int index) {
    clear_marks();
    TracedNode* node = head(version);
    nodes_.pointer("cur", node);
    for (int k = 0; k < index; k++) {
      if (node == nullptr) {
        break;
      }
      node = node->child(kRest);
      nodes_.pointer("cur", node);
    }
    if (node == nullptr) {
      nodes_.drop("cur");
      t_->note("v" + std::to_string(version) + " has no position " + std::to_string(index));
      return std::nullopt;
    }
    int value = node->value();
    mark(node, "path");
    nodes_.drop("cur");
    t_->note("Position " + std::to_string(index) + " of v" + std::to_string(version) + " holds " + std::to_string(value));
    return value;
  }

  // A version's values from the front, untraced.
  std::vector<int> values(int version) const {
    std::vector<int> found;
    for (const TracedNode* node = head(version); node != nullptr; node = node->child(kRest)) {
      found.push_back(node->peek());
    }
    return found;
  }

 private:
  // The first and last copies made, and the old node at the position where copying stopped.
  struct Prefix {
    TracedNode* first;
    TracedNode* last;
    TracedNode* old;
  };

  TracedNode* head(int version) const { return heads_[static_cast<std::size_t>(version)]; }

  // Copy the first `index` nodes of a version, linked in the same order.
  Prefix copy_prefix(int version, int index) {
    clear_marks();
    TracedNode* first = nullptr;
    TracedNode* last = nullptr;
    TracedNode* old = head(version);
    nodes_.pointer("old", old);
    for (int k = 0; k < index; k++) {
      int value = old->value();
      TracedNode* copy = nodes_.create(value);
      mark(copy, "frontier");
      if (last == nullptr) {
        first = copy;
      } else {
        last->set_child(kRest, copy);
      }
      last = copy;
      old = old->child(kRest);
      nodes_.pointer("old", old);
    }
    return {first, last, old};
  }

  // Link the copied nodes to `rest`, which the new version shares. Returns its first node.
  TracedNode* join(TracedNode* first, TracedNode* last, TracedNode* rest) {
    nodes_.drop("old");
    if (rest != nullptr) {
      mark(rest, "tree");
    }
    if (last == nullptr) {
      return rest;
    }
    if (rest != nullptr) {
      last->set_child(kRest, rest);
    }
    return first;
  }

  int add_version(TracedNode* head) {
    int number = count();
    heads_.push_back(head);
    if (head != nullptr) {
      // Name the versions that start at this node beside it.
      std::string names;
      for (std::size_t v = 0; v < heads_.size(); v++) {
        if (heads_[v] != nullptr && heads_[v]->id() == head->id()) {
          names += (names.empty() ? "v" : " v") + std::to_string(v);
        }
      }
      head->note(names);
    }
    std::string shown;
    for (int value : values(number)) {
      shown += (shown.empty() ? "" : " ") + std::to_string(value);
    }
    t_->set("v" + std::to_string(number), shown.empty() ? "empty" : shown);
    return number;
  }

  void mark(TracedNode* node, std::string_view state) {
    node->mark(state);
    marked_.push_back(node);
  }

  void clear_marks() {
    for (TracedNode* node : marked_) {
      node->mark("idle");
    }
    marked_.clear();
  }

  Tracer* t_;
  TracedNodes nodes_;
  std::vector<TracedNode*> heads_;
  std::vector<TracedNode*> marked_;  // nodes the last operation marked
};

void run(const Json& input, Tracer& t) {
  std::vector<int> values;
  for (const Json& value : input["values"].as_array()) {
    values.push_back(static_cast<int>(value.as_int()));
  }
  PersistentList lists(t, values);
  for (const Json& operation : input["operations"].as_array()) {
    const std::string& name = operation[0].as_string();
    int version = static_cast<int>(operation[1].as_int());
    if (version >= lists.count()) {
      t.note("There is no v" + std::to_string(version));
    } else if (name == "set") {
      lists.set(version, static_cast<int>(operation[2].as_int()), static_cast<int>(operation[3].as_int()));
    } else if (name == "insert") {
      lists.insert(version, static_cast<int>(operation[2].as_int()), static_cast<int>(operation[3].as_int()));
    } else if (name == "remove") {
      lists.remove(version, static_cast<int>(operation[2].as_int()));
    } else if (name == "push_front") {
      lists.insert(version, 0, static_cast<int>(operation[2].as_int()));
    } else if (name == "pop_front") {
      lists.remove(version, 0);
    } else if (name == "get") {
      lists.get(version, static_cast<int>(operation[2].as_int()));
    }
  }
}

ALGOVIZ_TOPIC("linear/persistent-list", run)

}  // namespace
