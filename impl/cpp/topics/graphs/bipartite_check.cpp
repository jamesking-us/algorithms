// Bipartite check: try to split the nodes into two sides so that every edge crosses between them.
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// If the graph is bipartite, side[u] is 0 or 1 and cycle is empty. Otherwise cycle lists the
// nodes of a cycle of odd length, which proves that no split exists.
struct Result {
  std::vector<int> side;
  std::vector<int> cycle;
};

// Two nodes on the same side are at the same depth: climb from both until the climbs meet.
std::vector<int> odd_cycle(TracedGraph& g, const std::vector<int>& parent, int u, int v) {
  std::vector<int> up_from_u{u};
  std::vector<int> up_from_v{v};
  g.mark_edge(u, v, "path");
  while (u != v) {
    g.mark_edge(u, parent[u], "path");
    g.mark_edge(v, parent[v], "path");
    u = parent[u];
    v = parent[v];
    up_from_u.push_back(u);
    up_from_v.push_back(v);
  }
  up_from_v.pop_back();  // the meeting point is already at the end of the other climb
  up_from_u.insert(up_from_u.end(), up_from_v.rbegin(), up_from_v.rend());
  return up_from_u;
}

// Two-colour an undirected graph breadth-first, one connected component at a time.
Result bipartite_check(TracedGraph& g, Tracer& t) {
  std::vector<int> side(g.size(), -1);
  std::vector<int> parent(g.size(), -1);
  TracedQueue queue = t.queue("queue", "g");

  for (int start = 0; start < g.size(); start++) {
    if (side[start] != -1) {
      continue;  // already coloured as part of an earlier component
    }
    side[start] = 0;
    g.set_value(start, 0);
    g.mark_node(start, "frontier");
    queue.push(start);
    while (!queue.empty()) {
      int u = queue.pop();
      g.mark_node(u, "active");
      for (int v : g.neighbors(u)) {
        if (side[v] == -1) {
          side[v] = 1 - side[u];  // a neighbour must go on the other side
          parent[v] = u;
          g.set_value(v, side[v]);
          g.mark_edge(u, v, "tree");
          g.mark_node(v, "frontier");
          queue.push(v);
        } else if (side[v] == side[u]) {
          std::vector<int> cycle = odd_cycle(g, parent, u, v);
          t.note(g.label(u) + " and " + g.label(v) + " are joined but on the same side: not bipartite");
          return {side, cycle};
        }
      }
      g.mark_node(u, "visited");
    }
  }

  t.note("Every edge joins side 0 to side 1: the graph is bipartite");
  return {side, {}};
}

void run(const Json& input, Tracer& t) {
  TracedGraph g = t.graph("g", input["graph"]);
  bipartite_check(g, t);
}

ALGOVIZ_TOPIC("graphs/bipartite-check", run)

}  // namespace
