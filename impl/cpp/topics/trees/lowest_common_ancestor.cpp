// Lowest common ancestor by binary lifting: a table of every node's 1st, 2nd, 4th, 8th... ancestor lets two nodes climb to where their paths meet in O(log n) jumps.
#include <algorithm>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// The number of rows: jumps of 1, 2, ..., 2^(levels - 1) add up to at least n - 1, the deepest depth.
int levels_for(int n) {
  int levels = 1;
  while ((1 << levels) < n) {
    ++levels;
  }
  return levels;
}

std::vector<std::string> row_labels(int levels) {
  std::vector<std::string> rows;
  for (int k = 0; k < levels; ++k) {
    rows.push_back(std::to_string(1 << k) + " up");
  }
  return rows;
}

std::vector<std::string> node_labels(const TracedGraph& tree) {
  std::vector<std::string> labels;
  for (int v = 0; v < tree.size(); ++v) {
    labels.push_back(tree.label(v));
  }
  return labels;
}

// Answers lowest-common-ancestor queries on a rooted tree.
//
// up[k][v] is the ancestor 2^k levels above v. The root counts as its own parent, so a
// jump past the top stops at the root. Each row follows from the row above:
// up[k][v] = up[k - 1][up[k - 1][v]], two jumps of half the length.
class BinaryLifting {
 public:
  BinaryLifting(Tracer& t, TracedGraph& tree, int root)
      : t_(t),
        tree_(tree),
        n_(tree.size()),
        levels_(levels_for(n_)),
        up_(t.table("up", row_labels(levels_), node_labels(tree))),
        depth_(static_cast<std::size_t>(n_), 0) {
    parents(root);
    fill();
  }

  // The deepest node that is an ancestor of both a and b (a node counts as its own ancestor).
  int lca(int a, int b) {
    for (int node : marked_) {
      tree_.mark_node(node, "idle");
    }
    marked_.clear();
    t_.note("Lowest common ancestor of " + tree_.label(a) + " and " + tree_.label(b));
    mark(a, "active");
    mark(b, "active");
    if (depth(a) < depth(b)) {
      std::swap(a, b);  // let a be the deeper one
    }
    int diff = depth(a) - depth(b);
    if (diff > 0) {
      t_.note(tree_.label(a) + " is " + std::to_string(diff) + " levels deeper: lift it by the powers of two that add up to " +
              std::to_string(diff));
    }
    for (int k = 0; k < levels_; ++k) {
      if ((diff >> k) & 1) {
        int above = up_.get(k, a);
        climb(a, above);
        a = above;
      }
    }
    if (a == b) {
      t_.note("They meet: one node was an ancestor of the other");
    } else {
      t_.note("Same depth, different nodes: lift both by each power of two, largest first, unless they would meet");
      for (int k = levels_ - 1; k >= 0; --k) {
        int above_a = up_.get(k, a);
        int above_b = up_.get(k, b);
        if (above_a != above_b) {  // still below the meeting point: take the jump
          climb(a, above_a);
          climb(b, above_b);
          a = above_a;
          b = above_b;
        }
      }
      int parent = up_.get(0, a);  // a and b are now children of the answer
      mark(a, "visited");
      mark(b, "visited");
      a = parent;
    }
    mark(a, "path");
    t_.set("lca", tree_.label(a));
    return a;
  }

 private:
  // Breadth-first from the root: every node's depth (beside it) and parent (row 1 up).
  void parents(int root) {
    t_.note("Breadth-first from the root: the depth of each node, and its parent in row 1 up");
    TracedQueue queue = t_.queue("queue", "tree");
    std::vector<bool> seen(static_cast<std::size_t>(n_), false);
    seen[static_cast<std::size_t>(root)] = true;
    tree_.set_value(root, 0);
    up_.set(0, root, root);  // the root is its own parent
    queue.push(root);
    while (!queue.empty()) {
      int u = queue.pop();
      for (int v : tree_.neighbors(u)) {
        if (!seen[static_cast<std::size_t>(v)]) {
          seen[static_cast<std::size_t>(v)] = true;
          depth_[static_cast<std::size_t>(v)] = depth(u) + 1;
          tree_.set_value(v, depth(v));
          up_.set(0, v, u);
          queue.push(v);
        }
      }
    }
  }

  // Row k from row k - 1: going up 2^k is going up 2^(k-1) twice.
  void fill() {
    for (int k = 1; k < levels_; ++k) {
      t_.note("Row " + std::to_string(1 << k) + " up: " + std::to_string(1 << (k - 1)) + " up, then " +
              std::to_string(1 << (k - 1)) + " up again from there");
      for (int v = 0; v < n_; ++v) {
        int halfway = up_.get(k - 1, v);
        int above = up_.get(k - 1, halfway);
        up_.set(k, v, above);
      }
    }
  }

  int depth(int v) const { return depth_[static_cast<std::size_t>(v)]; }

  // Show a climber leaving one node for another.
  void climb(int old_node, int new_node) {
    mark(old_node, "visited");
    mark(new_node, "active");
  }

  void mark(int node, std::string_view state) {
    tree_.mark_node(node, state);
    if (std::find(marked_.begin(), marked_.end(), node) == marked_.end()) {
      marked_.push_back(node);
    }
  }

  Tracer& t_;
  TracedGraph& tree_;
  int n_;
  int levels_;
  TracedGrid up_;
  std::vector<int> depth_;
  std::vector<int> marked_;  // nodes the last query marked
};

void run(const Json& input, Tracer& t) {
  TracedGraph tree = t.graph("tree", input["tree"]);
  BinaryLifting lifting(t, tree, static_cast<int>(input["root"].as_int()));
  for (const Json& query : input["queries"].as_array()) {
    lifting.lca(static_cast<int>(query[0].as_int()), static_cast<int>(query[1].as_int()));
  }
}

ALGOVIZ_TOPIC("trees/lowest-common-ancestor", run)

}  // namespace
