// Bellman-Ford: cheapest routes from one source when edge weights may be negative.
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
static double *bellman_ford(AvGraph *g, AvTracer *t, int source) {
  int n = av_graph_size(g);
  double *dist = AV_NEW(double, n);
  int *parent = AV_NEW(int, n);
  for (int v = 0; v < n; v++) {
    dist[v] = INFINITY;
    parent[v] = -1;
  }

  dist[source] = 0;
  av_graph_set_value(g, source, 0);
  av_graph_mark_node(g, source, "frontier");

  for (int number = 1; number <= n; ++number) {
    av_set(t, "pass", av_int(number));
    bool improved = false;
    for (int k = 0; k < av_graph_edge_count(g); k++) {
      AvEdge edge = av_graph_edge(g, k);
      int u = edge.u;
      int v = edge.v;
      double weight = edge.weight;
      av_graph_inspect(g, u, v);
      if (dist[u] + weight < dist[v]) {
        if (number == n) {
          // A cheapest route has at most n - 1 edges, so only a negative cycle explains this.
          parent[v] = u;
          mark_negative_cycle(g, v, parent);
          av_note(t, "Negative cycle: every trip round it lowers the cost, so no cheapest route exists");
          return NULL;
        }
        if (dist[v] == INFINITY) {
          av_graph_mark_node(g, v, "frontier");
        }
        if (parent[v] != u) {
          if (parent[v] != -1) {
            av_graph_mark_edge(g, parent[v], v, "idle");
          }
          av_graph_mark_edge(g, u, v, "tree");
          parent[v] = u;
        }
        dist[v] = dist[u] + weight;
        av_graph_set_value(g, v, dist[v]);
        improved = true;
      }
    }
    if (!improved) {
      break;  // a whole pass changed nothing, so no later pass can either
    }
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
  bellman_ford(g, t, (int)av_get_int(input, "source"));
}

ALGOVIZ_TOPIC("graphs/bellman-ford", run);
