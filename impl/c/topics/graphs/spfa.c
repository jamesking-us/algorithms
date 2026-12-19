// Shortest Path Faster Algorithm: Bellman-Ford that relaxes only the edges out of nodes whose cost just went down.
#include <math.h>

#include "algoviz/topic.h"

// Walk back from v along the edges that set each cost; after n steps the walk is inside the cycle.
static void mark_negative_cycle(AvGraph *g, int v, const int *parent) {
  int start = v;
  for (int step = 0; step < av_graph_size(g); ++step) {
    start = parent[start];
  }
  int node = start;
  do {
    av_graph_mark_node(g, node, "path");
    av_graph_mark_edge(g, parent[node], node, "path");
    node = parent[node];
  } while (node != start);
}

// Return the cost of the cheapest route from source to each node (infinity if none),
// or NULL if a negative cycle can be reached from source.
static double *spfa(AvGraph *g, AvTracer *t, int source) {
  int n = av_graph_size(g);
  double *dist = AV_NEW(double, n);
  int *parent = AV_NEW(int, n);
  int *edges_on_route = AV_NEW(int, n);  // how many edges the route that set each cost has
  const char **labels = AV_NEW(const char *, n);
  for (int u = 0; u < n; ++u) {
    dist[u] = INFINITY;
    parent[u] = -1;
    labels[u] = av_graph_label(g, u);
  }
  static const char *const rows[] = {"edges"};
  AvGrid *hops = av_table(t, "hops", rows, 1, labels, n);
  AvQueue *queue = av_queue(t, "queue", "g");
  bool *waiting = AV_NEW(bool, n);  // whether the node is in the queue

  dist[source] = 0;
  av_graph_set_value(g, source, 0);
  av_grid_set(hops, 0, source, 0);
  av_graph_mark_node(g, source, "frontier");
  av_queue_push(queue, source);
  waiting[source] = true;
  int relaxations = 0;

  while (!av_queue_empty(queue)) {
    int u = av_queue_pop(queue);
    waiting[u] = false;
    av_graph_mark_node(g, u, "active");
    for (int k = 0; k < av_graph_degree(g, u); k++) {
      int v = av_graph_neighbor(g, u, k);
      double weight = av_graph_weight(g, u, v);
      if (dist[u] + weight < dist[v]) {
        if (parent[v] != u) {
          if (parent[v] != -1) {
            av_graph_mark_edge(g, parent[v], v, "idle");
          }
          av_graph_mark_edge(g, u, v, "tree");
          parent[v] = u;
        }
        dist[v] = dist[u] + weight;
        av_graph_set_value(g, v, dist[v]);
        edges_on_route[v] = edges_on_route[u] + 1;
        av_grid_set(hops, 0, v, edges_on_route[v]);
        ++relaxations;
        av_set(t, "relaxations", av_int(relaxations));
        if (edges_on_route[v] >= n) {
          // A route with n edges visits some node twice, and going round that cycle made it cheaper.
          mark_negative_cycle(g, v, parent);
          av_note(t, "Negative cycle: a route of as many edges as there are nodes got cheaper by going round a loop");
          return NULL;
        }
        if (!waiting[v]) {
          av_queue_push(queue, v);
          waiting[v] = true;
          av_graph_mark_node(g, v, "frontier");
        }
      }
    }
    av_graph_mark_node(g, u, "visited");
  }

  for (int v = 0; v < n; ++v) {
    if (dist[v] < INFINITY) {
      av_graph_mark_node(g, v, "done");
    }
  }
  return dist;
}

static void run(const AvJson *input, AvTracer *t) {
  AvGraph *g = av_graph(t, "g", av_get(input, "graph"), NULL);
  spfa(g, t, (int)av_get_int(input, "source"));
}

ALGOVIZ_TOPIC("graphs/spfa", run);
