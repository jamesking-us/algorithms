// Heavy-light decomposition: cut a tree into chains so that any path crosses only O(log n) of them, and lay each chain out as one stretch of an array.
#include <algorithm>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

constexpr int kNone = -1;

// Path sums on a rooted tree whose nodes carry values.
//
// Every node's heavy child is the child with the largest subtree; the edge to it is heavy and
// the edges to its other children are light. Heavy edges join into chains. The chains are laid
// out one after another in `base`, each from its top node down, so every chain, and every
// stretch of one, is a contiguous range. Going down a light edge at least halves the subtree,
// so a path from any node to the root crosses at most log2(n) light edges.
class HeavyLight {
 public:
  HeavyLight(Tracer& t, TracedGraph& tree, int root, TracedArray& values)
      : t_(t),
        tree_(tree),
        values_(values),
        n_(tree.size()),
        parent_(static_cast<std::size_t>(n_), kNone),
        depth_(static_cast<std::size_t>(n_), 0),
        size_(static_cast<std::size_t>(n_), 0),
        heavy_(static_cast<std::size_t>(n_), kNone),
        children_(static_cast<std::size_t>(n_)),
        head_(static_cast<std::size_t>(n_), 0),
        pos_(static_cast<std::size_t>(n_), 0),
        node_at_(static_cast<std::size_t>(n_), 0),
        base_(t.array("base", std::vector<int>(static_cast<std::size_t>(n_), 0))),
        prefix_(t.array("prefix", std::vector<int>(static_cast<std::size_t>(n_ + 1), 0))) {
    t.legend("tree", "Heavy edge");
    t.legend("pivot", "Chain head");
    t_.note("Depth-first: the size of every subtree (beside each node), and each node's heavy child");
    sizes(root);
    t_.note("Lay out the chains: follow heavy edges first, so a chain fills consecutive positions (now beside each node)");
    tree_.mark_node(root, "pivot");
    decompose(root, root);
    prefix_sums();
  }

  // The sum of the values on the path from u to v: one chain segment at a time.
  int path_sum(int u, int v) {
    for (int node : marked_) {
      tree_.mark_node(node, head_[node] == node ? "pivot" : "idle");
    }
    marked_.clear();
    t_.note("Path from " + tree_.label(u) + " to " + tree_.label(v));
    mark(u, "target");
    mark(v, "target");
    int total = 0;
    int segments = 0;
    while (head_[u] != head_[v]) {
      // The node whose chain head is deeper climbs: its whole stretch up to that head is on the path.
      if (depth_[head_[u]] < depth_[head_[v]]) std::swap(u, v);
      int top = head_[u];
      total += segment(pos_[top], pos_[u]);
      ++segments;
      t_.set("segments", segments);
      u = parent_[top];  // cross the light edge above the chain
    }
    if (depth_[u] > depth_[v]) std::swap(u, v);
    t_.note("Both ends are on one chain now: one last stretch");
    total += segment(pos_[u], pos_[v]);
    ++segments;
    t_.set("segments", segments);
    t_.set("sum", total);
    base_.range("segment", 0, -1);
    return total;
  }

 private:
  // The size of u's subtree, and its heavy child: the child with the largest subtree (the first, on a tie).
  void sizes(int u) {
    size_[u] = 1;
    for (int v : tree_.neighbors(u)) {
      if (v == parent_[u]) continue;
      parent_[v] = u;
      depth_[v] = depth_[u] + 1;
      children_[u].push_back(v);
      sizes(v);
      size_[u] += size_[v];
      if (heavy_[u] == kNone || size_[v] > size_[heavy_[u]]) {
        heavy_[u] = v;
      }
    }
    tree_.set_value(u, size_[u]);
  }

  // Give u the next position, continue its chain down the heavy edge, then start a new chain at each light child.
  void decompose(int u, int head) {
    head_[u] = head;
    pos_[u] = next_pos_;
    node_at_[next_pos_] = u;
    ++next_pos_;
    tree_.set_value(u, pos_[u]);
    int value = values_.get(u);
    base_.set(pos_[u], value);
    if (heavy_[u] != kNone) {
      tree_.mark_edge(u, heavy_[u], "tree");
      decompose(heavy_[u], head);
    }
    for (int v : children_[u]) {
      if (v != heavy_[u]) {
        tree_.mark_node(v, "pivot");  // a light child starts a chain of its own
        decompose(v, v);
      }
    }
  }

  // prefix[i] is the sum of base[0..i-1], so any stretch of base sums with two reads.
  void prefix_sums() {
    t_.note("Prefix sums over base: the sum of base[l..r] is prefix[r + 1] - prefix[l]");
    int running = 0;
    for (int i = 0; i < n_; ++i) {
      running += base_.get(i);
      prefix_.set(i + 1, running);
    }
  }

  // The sum of base[lo..hi], a stretch of one chain, from two prefix sums.
  int segment(int lo, int hi) {
    base_.range("segment", lo, hi);
    for (int i = lo; i <= hi; ++i) {
      mark(node_at_[i], "path");
    }
    int upper = prefix_.get(hi + 1);
    int lower = prefix_.get(lo);
    return upper - lower;
  }

  void mark(int node, const std::string& state) {
    tree_.mark_node(node, state);
    if (std::find(marked_.begin(), marked_.end(), node) == marked_.end()) {
      marked_.push_back(node);
    }
  }

  Tracer& t_;
  TracedGraph& tree_;
  TracedArray& values_;
  int n_;
  std::vector<int> parent_;
  std::vector<int> depth_;
  std::vector<int> size_;
  std::vector<int> heavy_;
  std::vector<std::vector<int>> children_;
  std::vector<int> head_;     // the top node of each node's chain
  std::vector<int> pos_;      // each node's position in base
  std::vector<int> node_at_;  // the node at each position of base
  TracedArray base_;
  TracedArray prefix_;
  int next_pos_ = 0;
  std::vector<int> marked_;  // nodes the last query marked
};

void run(const Json& input, Tracer& t) {
  TracedGraph tree = t.graph("tree", input["tree"]);
  TracedArray values = t.array("values", input["values"].as_int_vector());
  HeavyLight decomposition(t, tree, static_cast<int>(input["root"].as_int()), values);
  for (const Json& query : input["queries"].as_array()) {
    decomposition.path_sum(static_cast<int>(query[0].as_int()), static_cast<int>(query[1].as_int()));
  }
}

ALGOVIZ_TOPIC("trees/heavy-light-decomposition", run)

}  // namespace
