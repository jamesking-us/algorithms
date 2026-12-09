// Topological sort (Kahn's algorithm): order the nodes so that every edge points forward.
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// Return every node in an order that respects the edges, or fewer nodes if there is a cycle.
std::vector<int> topological_sort(TracedGraph& g, Tracer& t) {
  std::vector<int> indegree(g.size(), 0);
  for (const Edge& edge : g.edges()) {
    ++indegree[edge.v];
  }
  TracedQueue ready = t.queue("ready", "g");
  TracedList order = t.list("order", "g");

  for (int u = 0; u < g.size(); ++u) {
    g.set_value(u, indegree[u]);
    if (indegree[u] == 0) {
      g.mark_node(u, "frontier");
      ready.push(u);
    }
  }

  while (!ready.empty()) {
    int u = ready.pop();
    g.mark_node(u, "active");
    order.append(u);
    for (int v : g.neighbors(u)) {
      --indegree[v];
      g.set_value(v, indegree[v]);
      if (indegree[v] == 0) {
        g.mark_node(v, "frontier");
        ready.push(v);
      }
    }
    g.mark_node(u, "done");
  }

  if (order.size() < g.size()) {
    for (int u = 0; u < g.size(); ++u) {
      if (indegree[u] > 0) {
        g.mark_node(u, "rejected");
      }
    }
    t.note("The nodes that are left wait on each other in a cycle: no order exists");
  }
  return order.to_vector();
}

void run(const Json& input, Tracer& t) {
  TracedGraph g = t.graph("g", input["graph"]);
  topological_sort(g, t);
}

ALGOVIZ_TOPIC("graphs/topological-sort", run)

}  // namespace
