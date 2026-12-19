// Connected components: split an undirected graph into its separate pieces.
#include "algoviz/topic.h"

// Return the component number of each node. Components are numbered from 1 as they are found.
static int *connected_components(AvGraph *g, AvTracer *t) {
  int *component = AV_NEW(int, av_graph_size(g));  // 0 means not reached yet
  int count = 0;
  AvQueue *queue = av_queue(t, "queue", "g");

  for (int start = 0; start < av_graph_size(g); ++start) {
    if (component[start] != 0) {
      continue;  // already part of an earlier component
    }
    ++count;
    av_set(t, "components", av_int(count));
    component[start] = count;
    av_graph_set_value(g, start, count);
    av_graph_mark_node(g, start, "frontier");
    av_queue_push(queue, start);

    while (!av_queue_empty(queue)) {
      int u = av_queue_pop(queue);
      av_graph_mark_node(g, u, "active");
      for (int k = 0; k < av_graph_degree(g, u); k++) {
        int v = av_graph_neighbor(g, u, k);
        if (component[v] == 0) {
          component[v] = count;
          av_graph_set_value(g, v, count);
          av_graph_mark_edge(g, u, v, "tree");
          av_graph_mark_node(g, v, "frontier");
          av_queue_push(queue, v);
        }
      }
      av_graph_mark_node(g, u, "visited");
    }
  }
  return component;
}

static void run(const AvJson *input, AvTracer *t) {
  AvGraph *g = av_graph(t, "g", av_get(input, "graph"), NULL);
  connected_components(g, t);
}

ALGOVIZ_TOPIC("graphs/connected-components", run);
