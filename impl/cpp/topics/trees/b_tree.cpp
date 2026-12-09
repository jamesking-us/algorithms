// A B-tree: a search tree whose nodes hold several keys, kept shallow by splitting full nodes.
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// Keys in a B-tree of a given order: the most children a node may have.
//
// A node holds at most `order - 1` keys in increasing order. A node that is not a leaf
// has one more child than it has keys: child `i` holds the keys that lie between key
// `i - 1` and key `i`. Every leaf is at the same depth.
class BTree {
 public:
  BTree(Tracer& t, int order) : t_(t), order_(order), nodes_(t.nodes("tree", "tree")) {}

  // Is the key in the tree? One node on each level is read.
  bool contains(int key) {
    TracedNode* node = root_;
    bool found = false;
    while (node != nullptr && !found) {
      nodes_.pointer("cur", node);
      int i = find(node, key);
      if (i < node->key_count() && node->peek_key(i) == key) {
        found = true;
      } else if (node->child_count() == 0) {
        node = nullptr;
      } else {
        node = node->child_at(i);
      }
    }
    nodes_.drop("cur");
    return found;
  }

  // Add a key to the leaf where it belongs, then split any node left too full. False if it was there.
  bool insert(int key) {
    if (root_ == nullptr) {
      root_ = nodes_.create_keys({key});
      nodes_.pointer("root", root_);
      return true;
    }
    // Walk down to a leaf, remembering each node passed and the child taken from it.
    std::vector<TracedNode*> path;
    std::vector<int> slots;
    TracedNode* node = root_;
    int i = 0;
    while (true) {
      nodes_.pointer("cur", node);
      i = find(node, key);
      if (i < node->key_count() && node->peek_key(i) == key) {
        nodes_.drop("cur");
        return false;
      }
      if (node->child_count() == 0) {
        break;
      }
      path.push_back(node);
      slots.push_back(i);
      node = node->child_at(i);
    }
    std::vector<int> keys = node->keys();
    keys.insert(keys.begin() + i, key);
    node->set_keys(keys);
    nodes_.drop("cur");

    // A node with `order` keys has one too many: split it, which may fill the node above.
    while (node->key_count() == order_) {
      node = split(node, path, slots);
    }
    return true;
  }

  TracedNode* root() const { return root_; }

 private:
  // The position in `node` of the first key that is not less than `key`.
  int find(TracedNode* node, int key) {
    int i = 0;
    while (i < node->key_count() && node->key(i) < key) {
      i++;
    }
    return i;
  }

  // Move the middle key of `node` up and the keys after it to a new node. Returns the node above.
  TracedNode* split(TracedNode* node, std::vector<TracedNode*>& path, std::vector<int>& slots) {
    std::vector<int> keys = node->keys();
    std::vector<TracedNode*> children = node->children();
    int middle = (order_ - 1) / 2;
    t_.note(std::to_string(order_) + " keys are one too many: move " + std::to_string(keys[middle]) +
            " up and split the rest around it");
    TracedNode* right = nodes_.create_keys(std::vector<int>(keys.begin() + middle + 1, keys.end()));
    TracedNode* above = nullptr;
    if (path.empty()) {
      // The root itself was split: the tree grows a level, at the top.
      above = nodes_.create_keys({keys[middle]});
      above->set_children({node, right});
      root_ = above;
      nodes_.pointer("root", root_);
    } else {
      above = path.back();
      path.pop_back();
      int slot = slots.back();
      slots.pop_back();
      std::vector<int> above_keys = above->keys();
      above_keys.insert(above_keys.begin() + slot, keys[middle]);
      above->set_keys(above_keys);
      std::vector<TracedNode*> above_children = above->children();
      above_children.insert(above_children.begin() + slot + 1, right);
      above->set_children(above_children);
    }
    if (!children.empty()) {
      right->set_children(std::vector<TracedNode*>(children.begin() + middle + 1, children.end()));
      node->set_children(std::vector<TracedNode*>(children.begin(), children.begin() + middle + 1));
    }
    node->set_keys(std::vector<int>(keys.begin(), keys.begin() + middle));
    return above;
  }

  Tracer& t_;
  int order_;
  TracedNodes nodes_;
  TracedNode* root_ = nullptr;
};

void run(const Json& input, Tracer& t) {
  int order = static_cast<int>(input["order"].as_int());
  BTree tree(t, order);
  t.set("order", order);
  for (const Json& operation : input["operations"].as_array()) {
    const std::string& name = operation[0].as_string();
    int key = static_cast<int>(operation[1].as_int());
    if (name == "insert") {
      tree.insert(key);
    } else if (name == "contains") {
      tree.contains(key);
    }
  }
}

ALGOVIZ_TOPIC("trees/b-tree", run)

}  // namespace
