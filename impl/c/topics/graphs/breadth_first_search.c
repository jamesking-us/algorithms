// Breadth-first search: visit nodes in order of their distance from the source.
#include "algoviz/topic.h"

// Return the number of edges on a shortest path from source to each node (-1 if none).
static int *breadth_first_search(AvGraph *g, AvTracer *t, int source) {
  int *dist = AV_NEW(int, av_graph_size(g));
  for (int node = 0; node < av_graph_size(g); node++) dist[node] = -1;
  AvQueue *queue = av_queue(t, "queue", "g");

  dist[source] = 0;
  av_graph_set_value(g, source, 0);
  av_graph_mark_node(g, source, "frontier");
  av_queue_push(queue, source);

  while (!av_queue_empty(queue)) {
    int u = av_queue_pop(queue);
    av_graph_mark_node(g, u, "active");
    for (int k = 0; k < av_graph_degree(g, u); k++) {
      int v = av_graph_neighbor(g, u, k);
      if (dist[v] == -1) {
        dist[v] = dist[u] + 1;
        av_graph_set_value(g, v, dist[v]);
        av_graph_mark_edge(g, u, v, "tree");
        av_graph_mark_node(g, v, "frontier");
        av_queue_push(queue, v);
      }
    }
    av_graph_mark_node(g, u, "visited");
  }
  return dist;
}

static void run(const AvJson *input, AvTracer *t) {
  AvGraph *g = av_graph(t, "g", av_get(input, "graph"), NULL);
  breadth_first_search(g, t, (int)av_get_int(input, "source"));
}

ALGOVIZ_TOPIC("graphs/breadth-first-search", run);
