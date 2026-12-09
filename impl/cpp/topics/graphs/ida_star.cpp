// IDA*: depth-first searches that give up beyond a bound on cost so far plus estimated cost to go, raising the bound each time.
#include <algorithm>
#include <optional>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// Depth-first searches from one source, each cut off where cost so far plus estimate exceeds a bound.
class BoundedSearch {
 public:
  BoundedSearch(TracedGraph& g, Tracer& t, TracedGrid& estimate, int goal)
      : g_(g), t_(t), estimate_(estimate), goal_(goal), on_path_(g.size(), false) {}

  // Depth-first search from u, reached at this cost, that never revisits its own path. Returns whether it reached the goal.
  bool search(int u, int cost, int bound) {
    int h = estimate_.get(0, u);
    int f = cost + h;
    g_.set_value(u, f);
    if (std::find(touched_.begin(), touched_.end(), u) == touched_.end()) {
      touched_.push_back(u);
    }
    if (f > bound) {
      g_.mark_node(u, "rejected");  // over the bound: this round goes no further here
      if (!next_bound || f < *next_bound) {
        next_bound = f;
        t_.set("next bound", f);
      }
      return false;
    }
    if (u == goal_) {
      path.push_back(u);
      route_cost = cost;
      return true;
    }

    g_.mark_node(u, "active");
    on_path_[u] = true;
    ++expanded;
    for (int v : g_.neighbors(u)) {
      if (!on_path_[v]) {
        g_.mark_edge(u, v, "tree");
        if (search(v, cost + static_cast<int>(g_.weight(u, v)), bound)) {
          path.push_back(u);
          return true;
        }
        g_.mark_edge(u, v, "idle");
      }
    }
    on_path_[u] = false;
    g_.mark_node(u, "visited");
    return false;
  }

  // Wipe this round's numbers and marks before the next round starts again from the source.
  void clear() {
    for (int u : touched_) {
      g_.clear_value(u);
      g_.mark_node(u, u == goal_ ? "target" : "idle");
    }
    touched_.clear();
  }

  std::vector<int> path;  // filled in backwards once the goal is found
  std::optional<int> next_bound;  // the smallest f that went over the bound in this round
  int expanded = 0;
  int route_cost = 0;  // what the route found costs

 private:
  TracedGraph& g_;
  Tracer& t_;
  TracedGrid& estimate_;  // one row: the estimated cost from each node to the goal
  int goal_;
  std::vector<bool> on_path_;
  std::vector<int> touched_;  // the nodes shown in this round
};

struct Result {
  std::vector<int> path;
  int rounds;
  int expanded;
};

// Return the nodes of a cheapest path from source to goal (empty if there is none),
// the number of rounds, and the number of node expansions over all rounds.
Result ida_star(TracedGraph& g, Tracer& t, TracedGrid& estimate, int source, int goal) {
  BoundedSearch search(g, t, estimate, goal);
  g.mark_node(goal, "target");
  int bound = estimate.get(0, source);
  int rounds = 0;
  while (true) {
    ++rounds;
    t.set("round", rounds);
    t.set("bound", bound);
    search.next_bound.reset();
    t.set("next bound", nullptr);
    bool found = search.search(source, 0, bound);
    t.set("expanded", search.expanded);
    if (found) {
      std::vector<int> path(search.path.rbegin(), search.path.rend());
      for (std::size_t k = 0; k < path.size(); ++k) {
        g.mark_node(path[k], "path");
        if (k > 0) {
          g.mark_edge(path[k - 1], path[k], "path");
        }
      }
      t.set("route cost", search.route_cost);
      return {path, rounds, search.expanded};
    }
    if (!search.next_bound) {
      t.note("Nothing went over the bound, so every route has been tried: there is no route to the goal");
      return {{}, rounds, search.expanded};
    }
    search.clear();
    bound = *search.next_bound;
  }
}

void run(const Json& input, Tracer& t) {
  TracedGraph g = t.graph("g", input["graph"]);
  TracedGrid estimate = t.grid("estimate", input["estimate"]);
  ida_star(g, t, estimate, static_cast<int>(input["source"].as_int()), static_cast<int>(input["goal"].as_int()));
}

ALGOVIZ_TOPIC("graphs/ida-star", run)

}  // namespace
