// Disjoint sets (union-find): a forest in which each tree is one set, named by its root.
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

class UnionFind {
 public:
  // Elements 0..count-1, each alone in its own set. The flags switch the optimisations.
  UnionFind(Tracer& t, int count, bool by_size, bool compress)
      : t_(t), nodes_(t.nodes("sets", "tree")), by_size_(by_size), compress_(compress) {
    for (int x = 0; x < count; ++x) {
      elements_.push_back(nodes_.create(x));
      sizes_.push_back(1);
    }
  }

  // The root of the tree that holds x. Two elements are in one set if their roots match.
  int find(int x) {
    TracedNode* cur = elements_[x];
    nodes_.pointer("cur", cur);
    while (cur->parent() != nullptr) {
      cur = cur->parent();
      nodes_.pointer("cur", cur);
    }
    TracedNode* root = cur;
    if (compress_) {
      // Path compression: point every node that was passed straight at the root.
      TracedNode* node = elements_[x];
      while (node != root && node->parent() != root) {
        TracedNode* above = node->parent();
        node->set_parent(root);
        node = above;
      }
    }
    nodes_.drop("cur");
    return root->peek();
  }

  // Merge the sets that hold a and b. Returns false if they were already one set.
  // (`union` is a keyword in C++, so the operation is called `unite` here.)
  bool unite(int a, int b) {
    int root_a = find(a);
    int root_b = find(b);
    if (root_a == root_b) {
      t_.note(std::to_string(a) + " and " + std::to_string(b) + " have the same root: they are already in one set");
      return false;
    }
    int small = root_a;  // without union by size, a's tree always goes under b's
    int large = root_b;
    if (by_size_) {
      if (sizes_[root_a] > sizes_[root_b]) {
        small = root_b;
        large = root_a;
      }
      t_.note("Union by size: root " + std::to_string(small) + " (size " + std::to_string(sizes_[small]) +
              ") goes under root " + std::to_string(large) + " (size " + std::to_string(sizes_[large]) + ")");
    }
    elements_[small]->set_parent(elements_[large]);
    sizes_[large] += sizes_[small];
    return true;
  }

  // Each element's parent, or -1 for a root, untraced.
  std::vector<int> parents() const {
    std::vector<int> result;
    for (const TracedNode* node : elements_) {
      result.push_back(node->parent() == nullptr ? -1 : node->parent()->peek());
    }
    return result;
  }

  // The number of elements in the tree under a root, untraced.
  int size_of(int root) const { return sizes_[root]; }

 private:
  Tracer& t_;
  TracedNodes nodes_;
  bool by_size_;
  bool compress_;
  std::vector<TracedNode*> elements_;
  std::vector<int> sizes_;  // elements in the tree under each root; stale for other nodes
};

void run(const Json& input, Tracer& t) {
  int count = static_cast<int>(input["size"].as_int());
  UnionFind sets(t, count, input["union_by_size"].as_bool(), input["path_compression"].as_bool());
  for (const Json& operation : input["operations"].as_array()) {
    const std::string& name = operation[0].as_string();
    int a = static_cast<int>(operation[1].as_int());
    if (name == "union") {
      int b = static_cast<int>(operation[2].as_int());
      t.note("Union " + std::to_string(a) + " and " + std::to_string(b));
      sets.unite(a, b);
    } else if (name == "find") {
      t.note("Find " + std::to_string(a));
      sets.find(a);
    }
  }
}

ALGOVIZ_TOPIC("hashing/union-find", run)

}  // namespace
