// Bellman-Ford: cheapest routes from one source when edge weights may be negative.
#include <limits>
#include <optional>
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
std::optional<std::vector<double>> bellman_ford(TracedGraph& g, Tracer& t, int source) {
  int n = g.size();
  std::vector<double> dist(n, INFINITY_COST);
  std::vector<int> parent(n, -1);

  dist[source] = 0;
  g.set_value(source, 0);
  g.mark_node(source, "frontier");

  for (int number = 1; number <= n; ++number) {
    t.set("pass", number);
    bool improved = false;
    for (const auto& [u, v, weight] : g.edges()) {
      g.inspect(u, v);
      if (dist[u] + weight < dist[v]) {
        if (number == n) {
          // A cheapest route has at most n - 1 edges, so only a negative cycle explains this.
          parent[v] = u;
          mark_negative_cycle(g, v, parent);
          t.note("Negative cycle: every trip round it lowers the cost, so no cheapest route exists");
          return std::nullopt;
        }
        if (dist[v] == INFINITY_COST) {
          g.mark_node(v, "frontier");
        }
        if (parent[v] != u) {
          if (parent[v] != -1) {
            g.mark_edge(parent[v], v, "idle");
          }
          g.mark_edge(u, v, "tree");
          parent[v] = u;
        }
        dist[v] = dist[u] + weight;
        g.set_value(v, dist[v]);
        improved = true;
      }
    }
    if (!improved) {
      break;  // a whole pass changed nothing, so no later pass can either
    }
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
  bellman_ford(g, t, static_cast<int>(input["source"].as_int()));
}

ALGOVIZ_TOPIC("graphs/bellman-ford", run)

}  // namespace
