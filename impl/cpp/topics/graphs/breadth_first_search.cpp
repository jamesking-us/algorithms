// Breadth-first search: visit nodes in order of their distance from the source.
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// Return the number of edges on a shortest path from source to each node (-1 if none).
std::vector<int> breadth_first_search(TracedGraph& g, Tracer& t, int source) {
  std::vector<int> dist(g.size(), -1);
  TracedQueue queue = t.queue("queue", "g");

  dist[source] = 0;
  g.set_value(source, 0);
  g.mark_node(source, "frontier");
  queue.push(source);

  while (!queue.empty()) {
    int u = queue.pop();
    g.mark_node(u, "active");
    for (int v : g.neighbors(u)) {
      if (dist[v] == -1) {
        dist[v] = dist[u] + 1;
        g.set_value(v, dist[v]);
        g.mark_edge(u, v, "tree");
        g.mark_node(v, "frontier");
        queue.push(v);
      }
    }
    g.mark_node(u, "visited");
  }
  return dist;
}

void run(const Json& input, Tracer& t) {
  TracedGraph g = t.graph("g", input["graph"]);
  breadth_first_search(g, t, static_cast<int>(input["source"].as_int()));
}

ALGOVIZ_TOPIC("graphs/breadth-first-search", run)

}  // namespace
