// Centroid decomposition: remove a node that splits the tree into pieces of at most half its size, and repeat in every piece.
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

constexpr int kNone = -1;

// Builds the centroid tree of a tree.
//
// A centroid of a tree of `total` nodes is a node whose removal leaves no piece of more than
// total / 2 nodes; every tree has one. Removing it and recursing into each piece gives the
// centroid tree: its root is the first centroid and the children of a centroid are the
// centroids of the pieces it left. Every piece is at most half the size of the one before,
// so the centroid tree is at most log2(n) + 1 levels deep.
class CentroidDecomposition {
 public:
  CentroidDecomposition(Tracer& t, TracedGraph& tree)
      : t_(t),
        tree_(tree),
        n_(tree.size()),
        removed_(static_cast<std::size_t>(n_), false),
        size_(static_cast<std::size_t>(n_), 0),
        centroids_(t.nodes("centroid tree", "tree")) {
    t.legend("done", "Removed centroid");
    t.legend("rejected", "Cut");
  }

  // The centroid tree of the piece that contains `entry`.
  TracedNode* decompose(int entry) { return decompose(entry, nullptr, ""); }

  // The centroids in the order they are found.
  const std::vector<int>& order() const { return order_; }

 private:
  TracedNode* decompose(int entry, TracedNode* above, const std::string& field) {
    int total = sizes(entry, kNone);
    if (total > 1) {
      t_.note("A piece of " + std::to_string(total) + " nodes: from " + tree_.label(entry) +
              ", step towards any part of more than " + std::to_string(total / 2));
    }
    int centroid = find(entry, total);
    removed_[centroid] = true;
    order_.push_back(centroid);
    tree_.mark_node(centroid, "done");
    TracedNode* node = centroids_.create(centroid, tree_.label(centroid));
    if (above != nullptr) {
      above->set_child(field, node);
    }
    std::vector<int> pieces;
    for (int v : tree_.neighbors(centroid)) {
      if (!removed_[v]) {
        pieces.push_back(v);
      }
    }
    for (int v : pieces) {
      tree_.mark_edge(centroid, v, "rejected");  // removing the centroid cuts its edges
    }
    if (!pieces.empty()) {
      const int count = static_cast<int>(pieces.size());
      t_.note("Remove " + tree_.label(centroid) + ": " + std::to_string(count) + (count > 1 ? " pieces" : " piece") +
              " left, none bigger than " + std::to_string(total / 2));
    }
    for (std::size_t k = 0; k < pieces.size(); ++k) {
      decompose(pieces[k], node, std::to_string(k));
    }
    return node;
  }

  // The size of u's subtree within its piece, with the piece hung from the node the search began at.
  int sizes(int u, int parent) {
    size_[u] = 1;
    for (int v : tree_.neighbors(u)) {
      if (v != parent && !removed_[v]) {
        size_[u] += sizes(v, u);
      }
    }
    tree_.set_value(u, size_[u]);
    return size_[u];
  }

  // Walk from the entry towards a part of more than total / 2 nodes until there is none.
  int find(int entry, int total) {
    int u = entry;
    int came_from = kNone;
    std::vector<int> walked = {u};
    tree_.mark_node(u, "active");
    while (true) {
      int heavier = kNone;
      for (int v : tree_.neighbors(u)) {
        if (heavier == kNone && v != came_from && !removed_[v] && 2 * size_[v] > total) {
          heavier = v;
        }
      }
      if (heavier == kNone) {
        break;  // every part below u is at most half, and so is the part above: total - size[u] < total / 2
      }
      came_from = u;
      u = heavier;
      walked.push_back(u);
      tree_.mark_node(u, "active");
    }
    for (std::size_t k = 0; k + 1 < walked.size(); ++k) {
      tree_.mark_node(walked[k], "idle");
    }
    return u;
  }

  Tracer& t_;
  TracedGraph& tree_;
  int n_;
  std::vector<bool> removed_;
  std::vector<int> size_;
  TracedNodes centroids_;
  std::vector<int> order_;
};

void run(const Json& input, Tracer& t) {
  TracedGraph tree = t.graph("tree", input["tree"]);
  CentroidDecomposition decomposition(t, tree);
  decomposition.decompose(static_cast<int>(input["start"].as_int()));
}

ALGOVIZ_TOPIC("trees/centroid-decomposition", run)

}  // namespace
