// Shortest paths in a DAG: put the nodes in topological order, then relax every edge once, in that order.
#include <limits>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

const double INFINITY_COST = std::numeric_limits<double>::infinity();

// Kahn's algorithm: return the nodes in an order where every edge points forward.
std::vector<int> topological_order(TracedGraph& g, Tracer& t) {
  std::vector<int> indegree(g.size(), 0);
  for (const Edge& e : g.edges()) {
    indegree[e.v] += 1;
  }
  TracedQueue ready = t.queue("ready", "g");
  TracedList order = t.list("order", "g");
  for (int u = 0; u < g.size(); ++u) {
    if (indegree[u] == 0) {
      ready.push(u);
    }
  }
  while (!ready.empty()) {
    int u = ready.pop();
    order.append(u);
    g.mark_node(u, "visited");
    for (int v : g.neighbors(u)) {
      indegree[v] -= 1;
      if (indegree[v] == 0) {
        ready.push(v);
      }
    }
  }
  return order.to_vector();
}

// Return the cost of the cheapest route from source to each node (infinity if none).
//
// With `longest`, return the cost of the dearest route instead (minus infinity if none).
// Edge weights may be negative; the graph must have no cycle.
std::vector<double> dag_shortest_paths(TracedGraph& g, Tracer& t, int source, bool longest) {
  std::vector<int> order = topological_order(g, t);
  if (longest) {
    t.note("Every edge points forward in this order. One pass keeps the larger candidate at each node: the longest routes");
  } else {
    t.note("Every edge points forward in this order, so one pass relaxes each edge after its tail is final");
  }
  const double unreached = longest ? -INFINITY_COST : INFINITY_COST;
  std::vector<double> dist(g.size(), unreached);
  std::vector<int> parent(g.size(), -1);
  dist[source] = 0;
  g.set_value(source, 0);

  for (int u : order) {
    if (dist[u] == unreached) {
      g.mark_node(u, "rejected");  // no route from the source reaches u
      continue;
    }
    g.mark_node(u, "active");
    for (int v : g.neighbors(u)) {
      double candidate = dist[u] + g.weight(u, v);
      bool better = longest ? candidate > dist[v] : candidate < dist[v];
      if (better) {
        if (parent[v] != -1) {
          g.mark_edge(parent[v], v, "idle");
        }
        dist[v] = candidate;
        parent[v] = u;
        g.set_value(v, candidate);
        g.mark_edge(u, v, "tree");
      }
    }
    g.mark_node(u, "done");
  }
  return dist;
}

void run(const Json& input, Tracer& t) {
  TracedGraph g = t.graph("g", input["graph"]);
  dag_shortest_paths(g, t, static_cast<int>(input["source"].as_int()), input["longest"].as_bool());
}

ALGOVIZ_TOPIC("graphs/dag-shortest-paths", run)

}  // namespace
