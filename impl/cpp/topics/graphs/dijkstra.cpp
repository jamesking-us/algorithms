// Dijkstra's algorithm: cheapest routes from one source when no edge weight is negative.
#include <limits>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

const double INFINITY_COST = std::numeric_limits<double>::infinity();

// Return the cost of the cheapest route from source to each node (infinity if none).
std::vector<double> dijkstra(TracedGraph& g, Tracer& t, int source) {
  std::vector<double> dist(g.size(), INFINITY_COST);
  std::vector<int> parent(g.size(), -1);
  std::vector<bool> done(g.size(), false);
  TracedPriorityQueue frontier = t.priority_queue("frontier", "g");

  dist[source] = 0;
  g.set_value(source, 0);
  g.mark_node(source, "frontier");
  frontier.push(source, 0);

  while (!frontier.empty()) {
    int u = frontier.pop();
    if (done[u]) {
      continue;  // a stale entry: u was settled earlier by a cheaper route
    }
    done[u] = true;
    g.mark_node(u, "active");
    for (int v : g.neighbors(u)) {
      double candidate = dist[u] + g.weight(u, v);
      if (candidate < dist[v]) {
        if (parent[v] != -1) {
          g.mark_edge(parent[v], v, "idle");
        }
        dist[v] = candidate;
        parent[v] = u;
        g.set_value(v, candidate);
        g.mark_edge(u, v, "tree");
        g.mark_node(v, "frontier");
        frontier.push(v, candidate);
      }
    }
    g.mark_node(u, "done");
  }
  return dist;
}

void run(const Json& input, Tracer& t) {
  TracedGraph g = t.graph("g", input["graph"]);
  dijkstra(g, t, static_cast<int>(input["source"].as_int()));
}

ALGOVIZ_TOPIC("graphs/dijkstra", run)

}  // namespace
