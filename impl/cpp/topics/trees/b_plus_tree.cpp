// A B+ tree: every key lives in a leaf, the nodes above only steer, and the leaves are linked in order.
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// Keys in a B+ tree of a given order: the most children an internal node may have.
//
// A leaf holds at most `order - 1` keys and a link to the next leaf on its right. An
// internal node holds at most `order - 1` separators and one more child than separators:
// child `i` holds the keys from separator `i - 1` up to, but not including, separator `i`.
// Every key is in a leaf, and every leaf is at the same depth.
class BPlusTree {
 public:
  BPlusTree(Tracer& t, int order) : t_(t), order_(order), nodes_(t.nodes("tree", "tree")) {}

  // Is the key in the tree? The search always goes down to a leaf.
  bool contains(int key) {
    clear_scan();
    if (root_ == nullptr) {
      return false;
    }
    TracedNode* node = root_;
    nodes_.pointer("cur", node);
    while (node->child_count() > 0) {
      int i = child_for(node, key);
      if (i > 0 && node->peek_key(i - 1) == key) {
        t_.note(std::to_string(key) +
                " is here only as a signpost: if the key is stored, it is in a leaf below, to the right");
      }
      node = node->child_at(i);
      nodes_.pointer("cur", node);
    }
    int i = position(node, key);
    bool found = i < node->key_count() && node->peek_key(i) == key;
    nodes_.drop("cur");
    return found;
  }

  // Add a key to the leaf where it belongs, then split any node left too full. False if it was there.
  bool insert(int key) {
    clear_scan();
    if (root_ == nullptr) {
      root_ = nodes_.create_keys({key});
      nodes_.pointer("root", root_);
      return true;
    }
    // Walk down to a leaf, remembering each node passed and the child taken from it.
    std::vector<TracedNode*> path;
    std::vector<int> slots;
    TracedNode* node = root_;
    nodes_.pointer("cur", node);
    while (node->child_count() > 0) {
      int i = child_for(node, key);
      path.push_back(node);
      slots.push_back(i);
      node = node->child_at(i);
      nodes_.pointer("cur", node);
    }
    int i = position(node, key);
    if (i < node->key_count() && node->peek_key(i) == key) {
      nodes_.drop("cur");
      return false;
    }
    std::vector<int> keys = node->keys();
    keys.insert(keys.begin() + i, key);
    node->set_keys(keys);
    nodes_.drop("cur");

    // A node with `order` keys has one too many. Splitting it adds a separator to the node above.
    if (node->key_count() == order_) {
      node = split_leaf(node, path, slots);
      while (node->key_count() == order_) {
        node = split_internal(node, path, slots);
      }
    }
    return true;
  }

  // Append every key from `low` to `high` inclusive to `found`, in increasing order.
  void range_scan(int low, int high, TracedList& found) {
    clear_scan();
    if (root_ == nullptr) {
      return;
    }
    t_.note("Keys from " + std::to_string(low) + " to " + std::to_string(high) +
            ": walk down once, to the leaf where " + std::to_string(low) + " would be");
    TracedNode* leaf = root_;
    nodes_.pointer("cur", leaf);
    while (leaf->child_count() > 0) {
      leaf = leaf->child_at(child_for(leaf, low));
      nodes_.pointer("cur", leaf);
    }
    t_.note("Now read along the leaves, following their links, until a key is greater than " + std::to_string(high));
    bool past = false;
    while (true) {
      int i = 0;
      while (i < leaf->key_count() && !past) {
        int key = leaf->key(i);
        if (key > high) {
          past = true;
        } else if (key >= low) {
          found.append(key);
        }
        i++;
      }
      leaf->mark("visited");
      scanned_.push_back(leaf);
      if (past || leaf->next() == nullptr) {
        break;
      }
      leaf = leaf->next();
      nodes_.pointer("cur", leaf);
    }
    nodes_.drop("cur");
  }

  TracedNode* root() const { return root_; }

  // The leftmost leaf, untraced.
  TracedNode* first_leaf() const {
    TracedNode* node = root_;
    while (node != nullptr && node->child_count() > 0) {
      node = node->child_at(0);
    }
    return node;
  }

  // The keys in increasing order, read along the chain of leaves, untraced.
  std::vector<int> to_vector() const {
    std::vector<int> keys;
    for (TracedNode* leaf = first_leaf(); leaf != nullptr; leaf = leaf->next()) {
      keys.insert(keys.end(), leaf->keys().begin(), leaf->keys().end());
    }
    return keys;
  }

 private:
  // The child of an internal node to follow for `key`: one past the last separator that is not greater.
  int child_for(TracedNode* node, int key) {
    int i = 0;
    while (i < node->key_count() && key >= node->key(i)) {
      i++;
    }
    return i;
  }

  // The position in a leaf of the first key that is not less than `key`.
  int position(TracedNode* leaf, int key) {
    int i = 0;
    while (i < leaf->key_count() && leaf->key(i) < key) {
      i++;
    }
    return i;
  }

  // Move the upper half of a leaf to a new leaf and COPY its first key up. Returns the node above.
  TracedNode* split_leaf(TracedNode* leaf, std::vector<TracedNode*>& path, std::vector<int>& slots) {
    std::vector<int> keys = leaf->keys();
    int middle = order_ / 2;
    t_.note(std::to_string(order_) + " keys are one too many for a leaf: " + std::to_string(keys[middle]) +
            " and the keys after it move to a new leaf, and a copy of " + std::to_string(keys[middle]) +
            " goes up as the separator");
    TracedNode* right = nodes_.create_keys(std::vector<int>(keys.begin() + middle, keys.end()));
    TracedNode* above = add_above(leaf, keys[middle], right, path, slots);
    if (leaf->next() != nullptr) {
      right->set_next(leaf->next());
    }
    leaf->set_next(right);  // the new leaf takes its place in the chain
    leaf->set_keys(std::vector<int>(keys.begin(), keys.begin() + middle));
    return above;
  }

  // MOVE the middle separator of an internal node up and those after it to a new node. Returns the node above.
  TracedNode* split_internal(TracedNode* node, std::vector<TracedNode*>& path, std::vector<int>& slots) {
    std::vector<int> keys = node->keys();
    std::vector<TracedNode*> children = node->children();
    int middle = order_ / 2;
    t_.note(std::to_string(order_) + " separators are one too many: " + std::to_string(keys[middle]) +
            " moves up, and the separators after it move to a new node");
    TracedNode* right = nodes_.create_keys(std::vector<int>(keys.begin() + middle + 1, keys.end()));
    TracedNode* above = add_above(node, keys[middle], right, path, slots);
    right->set_children(std::vector<TracedNode*>(children.begin() + middle + 1, children.end()));
    node->set_children(std::vector<TracedNode*>(children.begin(), children.begin() + middle + 1));
    node->set_keys(std::vector<int>(keys.begin(), keys.begin() + middle));
    return above;
  }

  // Put `separator` and the new node `right` into the parent of `node`, just after it. Returns the parent.
  TracedNode* add_above(TracedNode* node, int separator, TracedNode* right, std::vector<TracedNode*>& path,
                        std::vector<int>& slots) {
    if (path.empty()) {
      // The root itself was split: the tree grows a level, at the top.
      TracedNode* above = nodes_.create_keys({separator});
      above->set_children({node, right});
      root_ = above;
      nodes_.pointer("root", root_);
      return above;
    }
    TracedNode* above = path.back();
    path.pop_back();
    int slot = slots.back();
    slots.pop_back();
    std::vector<int> above_keys = above->keys();
    above_keys.insert(above_keys.begin() + slot, separator);
    above->set_keys(above_keys);
    std::vector<TracedNode*> above_children = above->children();
    above_children.insert(above_children.begin() + slot + 1, right);
    above->set_children(above_children);
    return above;
  }

  // Remove the marks the last range scan left on the leaves it read.
  void clear_scan() {
    for (TracedNode* leaf : scanned_) {
      leaf->mark("idle");
    }
    scanned_.clear();
  }

  Tracer& t_;
  int order_;
  TracedNodes nodes_;
  TracedNode* root_ = nullptr;
  std::vector<TracedNode*> scanned_;  // leaves still marked by the last range scan
};

void run(const Json& input, Tracer& t) {
  int order = static_cast<int>(input["order"].as_int());
  BPlusTree tree(t, order);
  t.set("order", order);
  for (const Json& operation : input["operations"].as_array()) {
    const std::string& name = operation[0].as_string();
    int first = static_cast<int>(operation[1].as_int());
    if (name == "insert") {
      tree.insert(first);
    } else if (name == "contains") {
      tree.contains(first);
    } else if (name == "range") {
      int last = static_cast<int>(operation[2].as_int());
      TracedList found = t.list("keys " + std::to_string(first) + ".." + std::to_string(last));
      tree.range_scan(first, last, found);
    }
  }
}

ALGOVIZ_TOPIC("trees/b-plus-tree", run)

}  // namespace
