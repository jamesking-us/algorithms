// Prim's algorithm: grow a minimum spanning tree outwards from one node.
#include <math.h>

#include "algoviz/topic.h"

// Return each node's parent in a minimum spanning tree of start's component.
// The tree's edges are (parent[v], v). The start node and unreachable nodes have parent -1.
static int *prim(AvGraph *g, AvTracer *t, int start) {
  int n = av_graph_size(g);
  double *cost = AV_NEW(double, n);  // the cheapest known edge joining each node to the tree
  int *parent = AV_NEW(int, n);
  bool *in_tree = AV_NEW(bool, n);
  for (int v = 0; v < n; v++) {
    cost[v] = INFINITY;
    parent[v] = -1;
  }
  AvPriorityQueue *frontier = av_priority_queue(t, "frontier", "g");
  double total = 0;

  cost[start] = 0;
  av_graph_set_value(g, start, 0);
  av_graph_mark_node(g, start, "frontier");
  av_priority_queue_push(frontier, start, 0);

  while (!av_priority_queue_empty(frontier)) {
    int u = av_priority_queue_pop(frontier);
    if (in_tree[u]) {
      continue;  // a stale entry: u joined the tree earlier by a cheaper edge
    }
    in_tree[u] = true;
    av_graph_mark_node(g, u, "active");
    if (parent[u] != -1) {
      av_graph_mark_edge(g, parent[u], u, "tree");
      total += cost[u];
      av_set(t, "total weight", av_real(total));
    }
    for (int k = 0; k < av_graph_degree(g, u); k++) {
      int v = av_graph_neighbor(g, u, k);
      double weight = av_graph_weight(g, u, v);
      if (!in_tree[v] && weight < cost[v]) {
        cost[v] = weight;
        parent[v] = u;
        av_graph_set_value(g, v, weight);
        av_graph_mark_node(g, v, "frontier");
        av_priority_queue_push(frontier, v, weight);
      }
    }
    av_graph_mark_node(g, u, "done");
  }
  return parent;
}

static void run(const AvJson *input, AvTracer *t) {
  AvGraph *g = av_graph(t, "g", av_get(input, "graph"), NULL);
  prim(g, t, (int)av_get_int(input, "start"));
}

ALGOVIZ_TOPIC("graphs/prim", run);
