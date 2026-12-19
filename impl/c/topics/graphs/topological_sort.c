// Topological sort (Kahn's algorithm): order the nodes so that every edge points forward.
#include "algoviz/topic.h"

// Return every node in an order that respects the edges, or fewer nodes if there is a cycle.
static const int *topological_sort(AvGraph *g, AvTracer *t) {
  int *indegree = AV_NEW(int, av_graph_size(g));
  for (int k = 0; k < av_graph_edge_count(g); ++k) {
    ++indegree[av_graph_edge(g, k).v];
  }
  AvQueue *ready = av_queue(t, "ready", "g");
  AvList *order = av_list(t, "order", "g");

  for (int u = 0; u < av_graph_size(g); ++u) {
    av_graph_set_value(g, u, indegree[u]);
    if (indegree[u] == 0) {
      av_graph_mark_node(g, u, "frontier");
      av_queue_push(ready, u);
    }
  }

  while (!av_queue_empty(ready)) {
    int u = av_queue_pop(ready);
    av_graph_mark_node(g, u, "active");
    av_list_append(order, u);
    for (int k = 0; k < av_graph_degree(g, u); k++) {
      int v = av_graph_neighbor(g, u, k);
      --indegree[v];
      av_graph_set_value(g, v, indegree[v]);
      if (indegree[v] == 0) {
        av_graph_mark_node(g, v, "frontier");
        av_queue_push(ready, v);
      }
    }
    av_graph_mark_node(g, u, "done");
  }

  if (av_list_size(order) < av_graph_size(g)) {
    for (int u = 0; u < av_graph_size(g); ++u) {
      if (indegree[u] > 0) {
        av_graph_mark_node(g, u, "rejected");
      }
    }
    av_note(t, "The nodes that are left wait on each other in a cycle: no order exists");
  }
  return av_list_values(order);
}

static void run(const AvJson *input, AvTracer *t) {
  AvGraph *g = av_graph(t, "g", av_get(input, "graph"), NULL);
  topological_sort(g, t);
}

ALGOVIZ_TOPIC("graphs/topological-sort", run);
