// A 2-3 tree: a search tree of 2-nodes and 3-nodes whose leaves are all at the same depth.
#include <algorithm>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// Keys in a 2-3 tree.
//
// A 2-node holds one key and, unless it is a leaf, two children; a 3-node holds two keys
// and three children. Child i holds the keys between key i - 1 and key i. A new key goes
// into a leaf. A leaf that then holds three keys is a 4-node, which is not allowed: it
// splits into two 2-nodes and pushes its middle key up into its parent, which may split in
// turn. Only a split of the root makes the tree taller, by one level at the top.
class TwoThreeTree {
 public:
  explicit TwoThreeTree(Tracer& t) : t_(t), nodes_(t.nodes("tree", "tree")) {}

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

  // Add a key to the leaf where its search ends, then split any 4-node on the way back up. False if it was there.
  bool insert(int key) {
    if (root_ == nullptr) {
      root_ = nodes_.create_keys({key});
      nodes_.pointer("root", root_);
      grow();
      return true;
    }
    // Walk down to a leaf, remembering the nodes passed.
    std::vector<TracedNode*> path;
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
      node = node->child_at(i);
    }
    std::vector<int> keys = node->keys();
    keys.insert(keys.begin() + i, key);
    node->set_keys(keys);
    nodes_.drop("cur");

    while (node->key_count() == 3) {
      node = split(node, path);
    }
    return true;
  }

 private:
  // The position in `node` of the first key that is not less than `key`: which child to follow.
  int find(TracedNode* node, int key) {
    int i = 0;
    while (i < node->key_count() && node->key(i) < key) {
      i++;
    }
    return i;
  }

  // Split the 4-node `node` into two 2-nodes and push its middle key up. Returns the node above.
  TracedNode* split(TracedNode* node, std::vector<TracedNode*>& path) {
    const int small = node->peek_key(0);
    const int middle = node->peek_key(1);
    const int large = node->peek_key(2);
    std::vector<TracedNode*> children = node->children();
    t_.note("[" + std::to_string(small) + ", " + std::to_string(middle) + ", " + std::to_string(large) +
            "] is a 4-node: push " + std::to_string(middle) + " up, keep " + std::to_string(small) + " and " +
            std::to_string(large) + " as two 2-nodes");
    TracedNode* right = nodes_.create_keys({large});
    TracedNode* above = nullptr;
    if (path.empty()) {
      // The root itself split: a new root above it, and every leaf is one level deeper.
      above = nodes_.create_keys({middle});
      above->set_children({node, right});
      root_ = above;
      nodes_.pointer("root", root_);
      grow();
    } else {
      above = path.back();
      path.pop_back();
      std::vector<TracedNode*> above_children = above->children();
      const long slot = std::find(above_children.begin(), above_children.end(), node) - above_children.begin();
      std::vector<int> above_keys = above->keys();
      above_keys.insert(above_keys.begin() + slot, middle);
      above->set_keys(above_keys);
      above_children.insert(above_children.begin() + slot + 1, right);
      above->set_children(above_children);
    }
    if (!children.empty()) {
      right->set_children({children[2], children[3]});
      node->set_children({children[0], children[1]});
    }
    node->set_keys({small});
    return above;
  }

  void grow() {
    height_++;
    t_.set("height", height_);
  }

  Tracer& t_;
  TracedNodes nodes_;
  TracedNode* root_ = nullptr;
  int height_ = 0;
};

void run(const Json& input, Tracer& t) {
  TwoThreeTree tree(t);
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

ALGOVIZ_TOPIC("trees/two-three-tree", run)

}  // namespace
