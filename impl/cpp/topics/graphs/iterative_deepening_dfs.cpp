// Iterative deepening depth-first search: depth-limited searches with limits 0, 1, 2, ... until one finds the target.
#include <algorithm>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// Depth-limited searches from one source. Each remembers only the path it is on.
class Deepening {
 public:
  Deepening(TracedGraph& g, Tracer& t, int target)
      : g_(g), t_(t), target_(target), beyond_(g.size()), on_path_(g.size(), false), visits_(g.size(), 0) {
    for (const Edge& edge : g.edges()) {  // untraced: is there anything past a node?
      beyond_[edge.u].push_back(edge.v);
      if (!g.directed()) {
        beyond_[edge.v].push_back(edge.u);
      }
    }
  }

  // Depth-first search from u that goes at most `budget` more edges and never revisits its own path.
  // Returns whether it reached the target. Sets cut_off if it stopped at a node with more beyond it.
  bool search(int u, int budget) {
    t_.enter("search", {{"node", g_.label(u)}, {"budget", budget}});
    ++visits_[u];
    ++total;
    g_.set_value(u, visits_[u]);
    if (u == target_) {
      path.push_back(u);
      t_.exit();
      return true;
    }
    touched_.push_back(u);
    if (budget == 0) {
      bool more = std::any_of(beyond_[u].begin(), beyond_[u].end(), [this](int v) { return !on_path_[v]; });
      if (more) {
        cut_off = true;  // the limit stopped us here: a deeper round may find more
        g_.mark_node(u, "frontier");
      } else {
        g_.mark_node(u, "visited");
      }
      t_.exit();
      return false;
    }

    g_.mark_node(u, "active");
    on_path_[u] = true;
    for (int v : g_.neighbors(u)) {
      if (!on_path_[v]) {
        g_.mark_edge(u, v, "tree");
        if (search(v, budget - 1)) {
          path.push_back(u);
          t_.exit();
          return true;
        }
        g_.mark_edge(u, v, "idle");
      }
    }
    on_path_[u] = false;
    g_.mark_node(u, "visited");
    t_.exit();
    return false;
  }

  // Forget this round's marks before the next round starts again from the source.
  void clear() {
    for (int u : touched_) {
      g_.mark_node(u, "idle");
    }
    touched_.clear();
  }

  int total = 0;
  std::vector<int> path;  // filled in backwards once the target is found
  bool cut_off = false;

 private:
  TracedGraph& g_;
  Tracer& t_;
  int target_;
  std::vector<std::vector<int>> beyond_;
  std::vector<bool> on_path_;
  std::vector<int> visits_;  // how often each node has been visited, over all rounds
  std::vector<int> touched_;  // the nodes marked in this round
};

// Return a fewest-edges path from source to target (empty if there is none) and the number of nodes visited.
std::pair<std::vector<int>, int> iterative_deepening(TracedGraph& g, Tracer& t, int source, int target) {
  Deepening search(g, t, target);
  g.mark_node(target, "target");
  int limit = 0;
  while (true) {
    t.set("limit", limit);
    int before = search.total;
    search.cut_off = false;
    bool found = search.search(source, limit);
    t.set("visited this round", search.total - before);
    t.set("visited in all", search.total);
    if (found) {
      std::vector<int> path(search.path.rbegin(), search.path.rend());
      for (std::size_t k = 0; k < path.size(); ++k) {
        g.mark_node(path[k], "path");
        if (k > 0) {
          g.mark_edge(path[k - 1], path[k], "path");
        }
      }
      return {path, search.total};
    }
    if (!search.cut_off) {
      t.note("Nothing was cut off by the limit, so every reachable node has been seen: there is no route");
      return {{}, search.total};
    }
    search.clear();
    ++limit;
  }
}

void run(const Json& input, Tracer& t) {
  TracedGraph g = t.graph("g", input["graph"]);
  iterative_deepening(g, t, static_cast<int>(input["source"].as_int()), static_cast<int>(input["target"].as_int()));
}

ALGOVIZ_TOPIC("graphs/iterative-deepening-dfs", run)

}  // namespace
