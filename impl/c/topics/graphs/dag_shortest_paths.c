// Shortest paths in a DAG: put the nodes in topological order, then relax every edge once, in that order.
#include "algoviz/topic.h"

#define INFINITY_COST INFINITY

// Kahn's algorithm: return the nodes in an order where every edge points forward.
static const int *topological_order(AvGraph *g, AvTracer *t, int *count) {
  int *indegree = AV_NEW(int, av_graph_size(g));
  for (int k = 0; k < av_graph_edge_count(g); k++) {
    indegree[av_graph_edge(g, k).v] += 1;
  }
  AvQueue *ready = av_queue(t, "ready", "g");
  AvList *order = av_list(t, "order", "g");
  for (int u = 0; u < av_graph_size(g); ++u) {
    if (indegree[u] == 0) {
      av_queue_push(ready, u);
    }
  }
  while (!av_queue_empty(ready)) {
    int u = av_queue_pop(ready);
    av_list_append(order, u);
    av_graph_mark_node(g, u, "visited");
    for (int k = 0; k < av_graph_degree(g, u); k++) {
      int v = av_graph_neighbor(g, u, k);
      indegree[v] -= 1;
      if (indegree[v] == 0) {
        av_queue_push(ready, v);
      }
    }
  }
  *count = av_list_size(order);
  return av_list_values(order);
}

// Return the cost of the cheapest route from source to each node (infinity if none).
//
// With `longest`, return the cost of the dearest route instead (minus infinity if none).
// Edge weights may be negative; the graph must have no cycle.
static double *dag_shortest_paths(AvGraph *g, AvTracer *t, int source, bool longest) {
  int count;
  const int *order = topological_order(g, t, &count);
  if (longest) {
    av_note(t, "Every edge points forward in this order. One pass keeps the larger candidate at each node: the longest routes");
  } else {
    av_note(t, "Every edge points forward in this order, so one pass relaxes each edge after its tail is final");
  }
  const double unreached = longest ? -INFINITY_COST : INFINITY_COST;
  double *dist = AV_NEW(double, av_graph_size(g));
  int *parent = AV_NEW(int, av_graph_size(g));
  for (int u = 0; u < av_graph_size(g); u++) {
    dist[u] = unreached;
    parent[u] = -1;
  }
  dist[source] = 0;
  av_graph_set_value(g, source, 0);

  for (int i = 0; i < count; i++) {
    int u = order[i];
    if (dist[u] == unreached) {
      av_graph_mark_node(g, u, "rejected");  // no route from the source reaches u
      continue;
    }
    av_graph_mark_node(g, u, "active");
    for (int k = 0; k < av_graph_degree(g, u); k++) {
      int v = av_graph_neighbor(g, u, k);
      double candidate = dist[u] + av_graph_weight(g, u, v);
      bool better = longest ? candidate > dist[v] : candidate < dist[v];
      if (better) {
        if (parent[v] != -1) {
          av_graph_mark_edge(g, parent[v], v, "idle");
        }
        dist[v] = candidate;
        parent[v] = u;
        av_graph_set_value(g, v, candidate);
        av_graph_mark_edge(g, u, v, "tree");
      }
    }
    av_graph_mark_node(g, u, "done");
  }
  return dist;
}

static void run(const AvJson *input, AvTracer *t) {
  AvGraph *g = av_graph(t, "g", av_get(input, "graph"), NULL);
  dag_shortest_paths(g, t, (int)av_get_int(input, "source"), av_get_bool(input, "longest"));
}

ALGOVIZ_TOPIC("graphs/dag-shortest-paths", run);
