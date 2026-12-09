// Floyd-Warshall: shortest distances between every pair of nodes, allowing one more stopover at a time.
#include <optional>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

using Known = std::vector<std::vector<bool>>;

// Record a route from i to j of this length if it beats the best one known.
void shorten(TracedGrid& dist, Known& known, int i, int j, int length) {
  if (!known[i][j] || length < dist.value(i, j)) {
    known[i][j] = true;
    dist.set(i, j, length);
  }
}

// Return the length of a shortest route from each node to each node (empty if there is none).
std::vector<std::vector<std::optional<int>>> floyd_warshall(TracedGraph& g, Tracer& t) {
  const int n = g.size();
  std::vector<std::string> labels;
  for (int u = 0; u < n; u++) {
    labels.push_back(g.label(u));
  }
  TracedGrid dist = t.table("dist", labels, labels);  // row: from, column: to
  Known known(n, std::vector<bool>(n, false));  // known[i][j]: some route from i to j has been found

  for (int u = 0; u < n; u++) {
    for (int v = 0; v < n; v++) {
      if (u == v) {
        known[u][u] = true;
        dist.set(u, u, 0);
      } else {
        dist.set_text(u, v, "∞");  // no route known yet
      }
    }
  }
  for (const Edge& edge : g.edges()) {
    shorten(dist, known, edge.u, edge.v, static_cast<int>(edge.weight));
    if (!g.directed()) {
      shorten(dist, known, edge.v, edge.u, static_cast<int>(edge.weight));
    }
  }

  for (int k = 0; k < n; k++) {
    g.mark_node(k, "active");  // from now on routes may also pass through k
    for (int i = 0; i < n; i++) {
      if (i == k || !known[i][k]) {
        continue;  // no route from i to k, so none from i through k
      }
      int to_k = dist.get(i, k);
      for (int j = 0; j < n; j++) {
        if (j == k || !known[k][j]) {
          continue;
        }
        int from_k = dist.get(k, j);
        shorten(dist, known, i, j, to_k + from_k);
      }
    }
    g.mark_node(k, "visited");
  }

  std::vector<std::vector<std::optional<int>>> result(n, std::vector<std::optional<int>>(n));
  for (int i = 0; i < n; i++) {
    for (int j = 0; j < n; j++) {
      if (known[i][j]) {
        result[i][j] = dist.value(i, j);
      }
    }
  }
  return result;
}

void run(const Json& input, Tracer& t) {
  TracedGraph g = t.graph("g", input["graph"]);
  floyd_warshall(g, t);
}

ALGOVIZ_TOPIC("graphs/floyd-warshall", run)

}  // namespace
