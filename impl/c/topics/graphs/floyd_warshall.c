// Floyd-Warshall: shortest distances between every pair of nodes, allowing one more stopover at a time.
#include "algoviz/topic.h"

// Record a route from i to j of this length if it beats the best one known.
// known[i * n + j]: some route from i to j has been found.
static void shorten(AvGrid *dist, bool *known, int n, int i, int j, int length) {
  if (!known[i * n + j] || length < av_grid_value(dist, i, j)) {
    known[i * n + j] = true;
    av_grid_set(dist, i, j, length);
  }
}

// Return the length of a shortest route from each node to each node, row by row; set *found_out to
// which of them exist.
static int *floyd_warshall(AvGraph *g, AvTracer *t, bool **found_out) {
  const int n = av_graph_size(g);
  const char **labels = AV_NEW(const char *, n);
  for (int u = 0; u < n; u++) {
    labels[u] = av_graph_label(g, u);
  }
  AvGrid *dist = av_table(t, "dist", labels, n, labels, n);  // row: from, column: to
  bool *known = AV_NEW(bool, n * n);  // known[i * n + j]: some route from i to j has been found

  for (int u = 0; u < n; u++) {
    for (int v = 0; v < n; v++) {
      if (u == v) {
        known[u * n + u] = true;
        av_grid_set(dist, u, u, 0);
      } else {
        av_grid_set_text(dist, u, v, "∞");  // no route known yet
      }
    }
  }
  for (int k = 0; k < av_graph_edge_count(g); k++) {
    AvEdge edge = av_graph_edge(g, k);
    shorten(dist, known, n, edge.u, edge.v, (int)edge.weight);
    if (!av_graph_directed(g)) {
      shorten(dist, known, n, edge.v, edge.u, (int)edge.weight);
    }
  }

  for (int k = 0; k < n; k++) {
    av_graph_mark_node(g, k, "active");  // from now on routes may also pass through k
    for (int i = 0; i < n; i++) {
      if (i == k || !known[i * n + k]) {
        continue;  // no route from i to k, so none from i through k
      }
      int to_k = av_grid_get(dist, i, k);
      for (int j = 0; j < n; j++) {
        if (j == k || !known[k * n + j]) {
          continue;
        }
        int from_k = av_grid_get(dist, k, j);
        shorten(dist, known, n, i, j, to_k + from_k);
      }
    }
    av_graph_mark_node(g, k, "visited");
  }

  int *result = AV_NEW(int, n * n);
  for (int i = 0; i < n; i++) {
    for (int j = 0; j < n; j++) {
      if (known[i * n + j]) {
        result[i * n + j] = av_grid_value(dist, i, j);
      }
    }
  }
  *found_out = known;
  return result;
}

static void run(const AvJson *input, AvTracer *t) {
  AvGraph *g = av_graph(t, "g", av_get(input, "graph"), NULL);
  bool *found;
  floyd_warshall(g, t, &found);
}

ALGOVIZ_TOPIC("graphs/floyd-warshall", run);
