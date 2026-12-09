// Johnson's algorithm: all-pairs shortest paths on a sparse graph, by making every weight non-negative and
// running Dijkstra from each node.
#include <optional>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

constexpr int kW = 0;  // the two rows of the weights table
constexpr int kNewW = 1;

// Walk back from v along the edges that set each cost; after n steps the walk is inside the cycle.
void mark_negative_cycle(TracedGraph& g, int v, const std::vector<int>& parent) {
  int start = v;
  for (int step = 0; step < g.size(); step++) {
    start = parent[start];
  }
  int node = start;
  do {
    g.mark_node(node, "path");
    g.mark_edge(parent[node], node, "path");
    node = parent[node];
  } while (node != start);
}

// Bellman-Ford from the new node q: return h, the cost of the cheapest route from q to each node.
// Returns nothing if the graph has a negative cycle. q reaches every node, so every h is known.
std::optional<std::vector<int>> potentials(TracedGraph& g, Tracer& t, int q) {
  const int n = g.size();
  std::vector<int> h(n, 0);
  std::vector<bool> reached(n, false);
  std::vector<int> parent(n, -1);
  reached[q] = true;
  g.set_value(q, 0);
  g.mark_node(q, "active");

  for (int number = 1; number <= n; number++) {
    t.set("pass", number);
    bool improved = false;
    for (const Edge& edge : g.edges()) {
      const int weight = static_cast<int>(edge.weight);
      g.inspect(edge.u, edge.v);
      if (reached[edge.u] && (!reached[edge.v] || h[edge.u] + weight < h[edge.v])) {
        parent[edge.v] = edge.u;
        if (number == n) {
          // A cheapest route has at most n - 1 edges, so only a negative cycle explains this.
          mark_negative_cycle(g, edge.v, parent);
          t.note("Negative cycle: every trip round it lowers the cost, so shortest paths do not exist");
          return std::nullopt;
        }
        reached[edge.v] = true;
        h[edge.v] = h[edge.u] + weight;
        g.set_value(edge.v, h[edge.v]);
        improved = true;
      }
    }
    if (!improved) {
      break;  // a whole pass changed nothing, so no later pass can either
    }
  }
  g.mark_node(q, "rejected");  // q has done its work
  return h;
}

// Return the cost of the cheapest route from source to each node, or -1 where there is none.
// No weight may be negative.
std::vector<int> dijkstra(TracedGraph& g, TracedPriorityQueue& frontier, int source) {
  std::vector<int> dist(g.size(), -1);
  std::vector<bool> done(g.size(), false);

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
      int candidate = dist[u] + static_cast<int>(g.weight(u, v));
      if (dist[v] == -1 || candidate < dist[v]) {
        dist[v] = candidate;
        g.set_value(v, candidate);
        g.mark_node(v, "frontier");
        frontier.push(v, candidate);
      }
    }
    g.mark_node(u, "done");
  }
  return dist;
}

// The graph and one more node, which has an edge of weight 0 to every other node.
Json with_new_node(const Json& graph, const Json& new_node) {
  Json::Array nodes = graph["nodes"].as_array();
  const int n = static_cast<int>(nodes.size());
  nodes.push_back(new_node);
  Json::Array edges;
  for (int v = 0; v < n; v++) {
    edges.push_back(Json(Json::Array{n, v, 0}));
  }
  for (const Json& edge : graph["edges"].as_array()) {
    edges.push_back(edge);
  }
  return Json(Json::Object{{"directed", true}, {"nodes", Json(nodes)}, {"edges", Json(edges)}});
}

using Distances = std::vector<std::vector<std::optional<int>>>;

// Return the cost of the cheapest route from each node to each node (empty where there is none).
// `graph` is a directed graph in the standard input shape; its weights may be negative.
// Returns nothing if it has a negative cycle.
std::optional<Distances> johnson(const Json& graph, const Json& new_node, Tracer& t) {
  const int n = static_cast<int>(graph["nodes"].size());
  std::vector<Edge> edges;
  for (const Json& edge : graph["edges"].as_array()) {
    edges.push_back({static_cast<int>(edge[0].as_int()), static_cast<int>(edge[1].as_int()), edge[2].as_double()});
  }

  // 1. Add a node with an edge of weight 0 to every other node, and measure from it.
  TracedGraph g = t.graph("g", with_new_node(graph, new_node));
  const std::optional<std::vector<int>> found = potentials(g, t, n);
  if (!found) {
    return std::nullopt;
  }
  const std::vector<int>& h = *found;

  // 2. Reweight: an edge u → v gains h(u) and loses h(v). No weight is negative afterwards.
  bool all_zero = true;
  for (int v = 0; v < n; v++) {
    all_zero = all_zero && h[v] == 0;
  }
  if (all_zero) {
    t.note("No edge is negative, so every h is 0 and reweighting changes nothing");
  }
  std::vector<std::string> names;
  for (const Edge& edge : edges) {
    names.push_back(g.label(edge.u) + "→" + g.label(edge.v));
  }
  TracedGrid weights = t.table("weights", {"w", "w'"}, names);
  Json::Array new_edges;
  for (int k = 0; k < static_cast<int>(edges.size()); k++) {
    const int u = edges[k].u;
    const int v = edges[k].v;
    const int weight = static_cast<int>(edges[k].weight);
    weights.set(kW, k, weight);
    weights.set(kNewW, k, weight + h[u] - h[v]);
    new_edges.push_back(Json(Json::Array{u, v, weight + h[u] - h[v]}));
  }
  TracedGraph reweighted = t.graph(
      "reweighted", Json(Json::Object{{"directed", true}, {"nodes", graph["nodes"]}, {"edges", Json(new_edges)}}));

  // 3. Dijkstra from every node of the reweighted graph, and take the change back out of each distance.
  TracedPriorityQueue frontier = t.priority_queue("frontier", "reweighted");
  std::vector<std::string> labels;
  for (int v = 0; v < n; v++) {
    labels.push_back(g.label(v));
  }
  TracedGrid dist = t.table("dist", labels, labels);  // row: from, column: to
  Distances result(n, std::vector<std::optional<int>>(n));
  std::vector<bool> shown(n, false);
  for (int source = 0; source < n; source++) {
    t.set("source", labels[source]);
    if (source == 1) {
      t.note("The other sources run Dijkstra in the same way: from here on only its results are shown");
    }
    if (source >= 1) {
      t.pause();
    }
    const std::vector<int> reached = dijkstra(reweighted, frontier, source);
    if (source >= 1) {
      t.resume();
      for (int v = 0; v < n; v++) {
        if (reached[v] != -1) {
          reweighted.set_value(v, reached[v]);
          if (!shown[v]) {
            reweighted.mark_node(v, "done");
          }
        } else if (shown[v]) {
          reweighted.clear_value(v);
          reweighted.mark_node(v, "idle");
        }
      }
    }
    if (source == 0) {
      t.note("Every route from u to v changed by the same amount, h(u) − h(v). Take it back out: distance = "
             "reweighted distance − h(u) + h(v)");
    }
    for (int v = 0; v < n; v++) {
      shown[v] = reached[v] != -1;
      if (reached[v] != -1) {
        result[source][v] = reached[v] - h[source] + h[v];
        dist.set(source, v, reached[v] - h[source] + h[v]);
      }
    }
  }
  return result;
}

void run(const Json& input, Tracer& t) {
  johnson(input["graph"], input["new_node"], t);
}

ALGOVIZ_TOPIC("graphs/johnson-all-pairs", run)

}  // namespace
