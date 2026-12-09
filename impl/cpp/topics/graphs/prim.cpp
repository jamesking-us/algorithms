// Prim's algorithm: grow a minimum spanning tree outwards from one node.
#include <limits>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

const double INFINITY_COST = std::numeric_limits<double>::infinity();

// Return each node's parent in a minimum spanning tree of start's component.
// The tree's edges are (parent[v], v). The start node and unreachable nodes have parent -1.
std::vector<int> prim(TracedGraph& g, Tracer& t, int start) {
  std::vector<double> cost(g.size(), INFINITY_COST);  // the cheapest known edge joining each node to the tree
  std::vector<int> parent(g.size(), -1);
  std::vector<bool> in_tree(g.size(), false);
  TracedPriorityQueue frontier = t.priority_queue("frontier", "g");
  double total = 0;

  cost[start] = 0;
  g.set_value(start, 0);
  g.mark_node(start, "frontier");
  frontier.push(start, 0);

  while (!frontier.empty()) {
    int u = frontier.pop();
    if (in_tree[u]) {
      continue;  // a stale entry: u joined the tree earlier by a cheaper edge
    }
    in_tree[u] = true;
    g.mark_node(u, "active");
    if (parent[u] != -1) {
      g.mark_edge(parent[u], u, "tree");
      total += cost[u];
      t.set("total weight", total);
    }
    for (int v : g.neighbors(u)) {
      double weight = g.weight(u, v);
      if (!in_tree[v] && weight < cost[v]) {
        cost[v] = weight;
        parent[v] = u;
        g.set_value(v, weight);
        g.mark_node(v, "frontier");
        frontier.push(v, weight);
      }
    }
    g.mark_node(u, "done");
  }
  return parent;
}

void run(const Json& input, Tracer& t) {
  TracedGraph g = t.graph("g", input["graph"]);
  prim(g, t, static_cast<int>(input["start"].as_int()));
}

ALGOVIZ_TOPIC("graphs/prim", run)

}  // namespace
