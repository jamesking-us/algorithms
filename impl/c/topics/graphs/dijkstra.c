// Dijkstra's algorithm: cheapest routes from one source when no edge weight is negative.
#include <math.h>

#include "algoviz/topic.h"

// Return the cost of the cheapest route from source to each node (infinity if none).
static double *dijkstra(AvGraph *g, AvTracer *t, int source) {
  int n = av_graph_size(g);
  double *dist = AV_NEW(double, n);
  int *parent = AV_NEW(int, n);
  bool *done = AV_NEW(bool, n);
  for (int v = 0; v < n; v++) {
    dist[v] = INFINITY;
    parent[v] = -1;
  }
  AvPriorityQueue *frontier = av_priority_queue(t, "frontier", "g");

  dist[source] = 0;
  av_graph_set_value(g, source, 0);
  av_graph_mark_node(g, source, "frontier");
  av_priority_queue_push(frontier, source, 0);

  while (!av_priority_queue_empty(frontier)) {
    int u = av_priority_queue_pop(frontier);
    if (done[u]) {
      continue;  // a stale entry: u was settled earlier by a cheaper route
    }
    done[u] = true;
    av_graph_mark_node(g, u, "active");
    for (int k = 0; k < av_graph_degree(g, u); k++) {
      int v = av_graph_neighbor(g, u, k);
      double candidate = dist[u] + av_graph_weight(g, u, v);
      if (candidate < dist[v]) {
        if (parent[v] != -1) {
          av_graph_mark_edge(g, parent[v], v, "idle");
        }
        dist[v] = candidate;
        parent[v] = u;
        av_graph_set_value(g, v, candidate);
        av_graph_mark_edge(g, u, v, "tree");
        av_graph_mark_node(g, v, "frontier");
        av_priority_queue_push(frontier, v, candidate);
      }
    }
    av_graph_mark_node(g, u, "done");
  }
  return dist;
}

static void run(const AvJson *input, AvTracer *t) {
  AvGraph *g = av_graph(t, "g", av_get(input, "graph"), NULL);
  dijkstra(g, t, (int)av_get_int(input, "source"));
}

ALGOVIZ_TOPIC("graphs/dijkstra", run);
