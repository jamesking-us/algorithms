// Edmonds' blossom algorithm: a largest matching in any graph, shrinking odd cycles so that augmenting paths can be found.
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// An undirected graph and a matching in it, grown one augmenting path at a time.
//
// A search from a free root builds a tree of alternating paths. Even nodes are an even number of
// steps from the root (the root itself, and nodes reached along a matched edge); odd nodes are
// reached along an unmatched edge. An edge between two even nodes closes an odd cycle, a blossom:
// every node on it can be reached with an even number of steps one way round or the other, so the
// whole cycle is treated as one even node, its base. `base_[v]` is the base of the outermost blossom
// holding v, and `parent_` remembers how to walk round it when the path is finally flipped.
class Blossom {
 public:
  Blossom(TracedGraph& g, Tracer& t)
      : g_(g),
        t_(t),
        match_(g.size(), -1),
        parent_(g.size(), -1),
        base_(g.size()),
        even_(g.size(), false),
        in_blossom_(g.size(), false),
        queue_(t.queue("queue", "g")),
        node_shown_(g.size(), "idle"),
        edge_shown_(g.size(), std::vector<std::string>(g.size(), "idle")) {
    for (int v = 0; v < g.size(); ++v) {
      base_[v] = v;
    }
  }

  // Each node's partner, or -1 if it is free.
  const std::vector<int>& match() const { return match_; }

  // Start from the given matched pairs and search from every free node. Returns the number of pairs.
  int grow(const std::vector<std::vector<int>>& start) {
    for (const std::vector<int>& pair : start) {
      match_[pair[0]] = pair[1];
      match_[pair[1]] = pair[0];
      paint_edge(pair[0], pair[1], "path");
    }
    for (int v = 0; v < g_.size(); ++v) {
      paint(v);
    }
    int pairs = static_cast<int>(start.size());
    t_.set("pairs", pairs);
    for (int root = 0; root < g_.size(); ++root) {
      if (match_[root] == -1) {
        int end = find_path(root);
        if (end != -1) {
          augment(end);
          pairs += 1;
          t_.set("pairs", pairs);
        } else {
          t_.note("No augmenting path starts at " + g_.label(root) + ": it stays free");
        }
        reset();
      }
    }
    return pairs;
  }

 private:
  // -- what the picture shows ---------------------------------------------------------------

  // Mark node v by its role in the search, if that changed.
  void paint(int v) {
    std::string state;
    if (v == root_) {
      state = "pivot";
    } else if (in_blossom_[v]) {
      state = "target";
    } else if (even_[v]) {
      state = "frontier";
    } else if (parent_[v] != -1) {
      state = "visited";
    } else if (match_[v] != -1) {
      state = "path";
    } else {
      state = "idle";
    }
    if (node_shown_[v] != state) {
      node_shown_[v] = state;
      g_.mark_node(v, state);
    }
  }

  void paint_edge(int u, int v, const std::string& state) {
    if (edge_shown_[u][v] != state) {
      edge_shown_[u][v] = state;
      edge_shown_[v][u] = state;
      g_.mark_edge(u, v, state);
    }
  }

  std::string names(const std::vector<int>& nodes) const {
    std::string text;
    for (std::size_t i = 0; i < nodes.size(); ++i) {
      text += (i > 0 ? " " : "") + g_.label(nodes[i]);
    }
    return text;
  }

  // -- the search ---------------------------------------------------------------------------

  // The base where the tree paths from two even nodes back to the root first meet.
  int common_base(int a, int b) const {
    std::vector<bool> seen(g_.size(), false);
    while (true) {
      a = base_[a];
      seen[a] = true;
      if (match_[a] == -1) {
        break;  // a is the root
      }
      a = parent_[match_[a]];
    }
    while (true) {
      b = base_[b];
      if (seen[b]) {
        return b;
      }
      b = parent_[match_[b]];
    }
  }

  // Walk from even node v up to the base `top`, flagging the blossoms passed.
  //
  // Each odd node on the way gets `child` as its new parent, so that later a path can leave it
  // in the other direction round the cycle.
  void mark_cycle(int v, int top, int child, std::vector<bool>& cycle) {
    while (base_[v] != top) {
      cycle[base_[v]] = true;
      cycle[base_[match_[v]]] = true;
      parent_[v] = child;
      child = match_[v];
      v = parent_[match_[v]];
    }
  }

  // Edge v-w joins two even nodes: shrink the odd cycle it closes into one blossom.
  void shrink(int v, int w) {
    const int n = g_.size();
    int top = common_base(v, w);
    std::vector<bool> cycle(n, false);
    mark_cycle(v, top, w, cycle);
    mark_cycle(w, top, v, cycle);
    paint_edge(v, w, "target");
    for (int i = 0; i < n; ++i) {
      if (cycle[base_[i]]) {
        base_[i] = top;
        if (!even_[i]) {
          even_[i] = true;  // an odd node of the blossom can now be left by an unmatched edge
          queue_.push(i);
        }
      }
    }
    std::vector<int> members;
    for (int i = 0; i < n; ++i) {
      if (base_[i] == top) {
        members.push_back(i);
      }
    }
    for (int i : members) {
      in_blossom_[i] = true;
      paint(i);
    }
    t_.note("Odd cycle: blossom " + names(members) + " shrinks into its base " + g_.label(top) + ", an even node");
  }

  // Search from a free root. Returns the free node an augmenting path reaches, or -1.
  int find_path(int root) {
    root_ = root;
    even_[root] = true;
    paint(root);
    queue_.push(root);
    while (!queue_.empty()) {
      int v = queue_.pop();
      g_.mark_node(v, "active");
      node_shown_[v] = "active";
      for (int w : g_.neighbors(v)) {
        if (base_[v] == base_[w] || match_[v] == w) {
          continue;  // inside one blossom, or the matched edge already in the tree
        }
        if (w == root || (match_[w] != -1 && parent_[match_[w]] != -1)) {
          shrink(v, w);  // w is even too
        } else if (parent_[w] == -1) {
          parent_[w] = v;
          paint_edge(v, w, "tree");
          paint(w);
          if (match_[w] == -1) {
            while (!queue_.empty()) {
              queue_.pop();
            }
            return w;
          }
          int partner = match_[w];
          even_[partner] = true;
          paint(partner);
          queue_.push(partner);
        }
      }
      paint(v);
    }
    return -1;
  }

  // Flip every edge on the path from the root to the free node `end`.
  void augment(int end) {
    std::vector<int> path;
    for (int v = end; v != -1; v = match_[parent_[v]]) {
      path.push_back(v);
      path.push_back(parent_[v]);
    }
    t_.note("Augmenting path " + names(path) + ": every edge on it changes sides");
    int v = end;
    while (v != -1) {
      int previous = parent_[v];
      int after = match_[previous];
      if (after != -1) {
        paint_edge(previous, after, "idle");
      }
      match_[v] = previous;
      match_[previous] = v;
      paint_edge(v, previous, "path");
      v = after;
    }
  }

  // Forget the search: only the matching stays on screen.
  void reset() {
    const int n = g_.size();
    root_ = -1;
    for (int v = 0; v < n; ++v) {
      parent_[v] = -1;
      base_[v] = v;
      even_[v] = false;
      in_blossom_[v] = false;
    }
    for (int v = 0; v < n; ++v) {
      paint(v);
    }
    for (const Edge& e : g_.edges()) {
      paint_edge(e.u, e.v, match_[e.u] == e.v ? "path" : "idle");
    }
  }

  TracedGraph& g_;
  Tracer& t_;
  std::vector<int> match_;   // each node's partner, or -1 if it is free
  std::vector<int> parent_;  // an odd node's predecessor on the alternating path back to the root
  std::vector<int> base_;
  std::vector<bool> even_;
  std::vector<bool> in_blossom_;
  int root_ = -1;
  TracedQueue queue_;
  std::vector<std::string> node_shown_;
  std::vector<std::vector<std::string>> edge_shown_;
};

// Return each node's partner in a largest matching (-1 if it has none), starting from the pairs given.
std::vector<int> maximum_matching(TracedGraph& g, Tracer& t, const std::vector<std::vector<int>>& start) {
  Blossom blossom(g, t);
  blossom.grow(start);
  return blossom.match();
}

void run(const Json& input, Tracer& t) {
  t.legend("pivot", "Root");
  t.legend("frontier", "Even");
  t.legend("visited", "Odd");
  t.legend("target", "Blossom");
  t.legend("path", "Matched");
  TracedGraph g = t.graph("g", input["graph"]);
  std::vector<std::vector<int>> start;
  for (const Json& pair : input["matching"].as_array()) {
    start.push_back(pair.as_int_vector());
  }
  maximum_matching(g, t, start);
}

ALGOVIZ_TOPIC("graphs/edmonds-blossom", run)

}  // namespace
