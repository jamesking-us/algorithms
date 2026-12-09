// Shortest Path Faster Algorithm: Bellman-Ford that relaxes only the edges out of nodes whose cost just went down.
#include <limits>
#include <optional>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

const double INFINITY_COST = std::numeric_limits<double>::infinity();

// Walk back from v along the edges that set each cost; after n steps the walk is inside the cycle.
void mark_negative_cycle(TracedGraph& g, int v, const std::vector<int>& parent) {
  int start = v;
  for (int step = 0; step < g.size(); ++step) {
    start = parent[start];
  }
  int node = start;
  do {
    g.mark_node(node, "path");
    g.mark_edge(parent[node], node, "path");
    node = parent[node];
  } while (node != start);
}

// Return the cost of the cheapest route from source to each node (infinity if none),
// or nothing if a negative cycle can be reached from source.
std::optional<std::vector<double>> spfa(TracedGraph& g, Tracer& t, int source) {
  int n = g.size();
  std::vector<double> dist(n, INFINITY_COST);
  std::vector<int> parent(n, -1);
  std::vector<int> edges_on_route(n, 0);  // how many edges the route that set each cost has
  std::vector<std::string> labels;
  for (int u = 0; u < n; ++u) {
    labels.push_back(g.label(u));
  }
  TracedGrid hops = t.table("hops", {"edges"}, labels);
  TracedQueue queue = t.queue("queue", "g");
  std::vector<bool> waiting(n, false);  // whether the node is in the queue

  dist[source] = 0;
  g.set_value(source, 0);
  hops.set(0, source, 0);
  g.mark_node(source, "frontier");
  queue.push(source);
  waiting[source] = true;
  int relaxations = 0;

  while (!queue.empty()) {
    int u = queue.pop();
    waiting[u] = false;
    g.mark_node(u, "active");
    for (int v : g.neighbors(u)) {
      double weight = g.weight(u, v);
      if (dist[u] + weight < dist[v]) {
        if (parent[v] != u) {
          if (parent[v] != -1) {
            g.mark_edge(parent[v], v, "idle");
          }
          g.mark_edge(u, v, "tree");
          parent[v] = u;
        }
        dist[v] = dist[u] + weight;
        g.set_value(v, dist[v]);
        edges_on_route[v] = edges_on_route[u] + 1;
        hops.set(0, v, edges_on_route[v]);
        ++relaxations;
        t.set("relaxations", relaxations);
        if (edges_on_route[v] >= n) {
          // A route with n edges visits some node twice, and going round that cycle made it cheaper.
          mark_negative_cycle(g, v, parent);
          t.note("Negative cycle: a route of as many edges as there are nodes got cheaper by going round a loop");
          return std::nullopt;
        }
        if (!waiting[v]) {
          queue.push(v);
          waiting[v] = true;
          g.mark_node(v, "frontier");
        }
      }
    }
    g.mark_node(u, "visited");
  }

  for (int v = 0; v < n; ++v) {
    if (dist[v] < INFINITY_COST) {
      g.mark_node(v, "done");
    }
  }
  return dist;
}

void run(const Json& input, Tracer& t) {
  TracedGraph g = t.graph("g", input["graph"]);
  spfa(g, t, static_cast<int>(input["source"].as_int()));
}

ALGOVIZ_TOPIC("graphs/spfa", run)

}  // namespace
