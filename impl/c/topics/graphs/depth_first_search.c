// Depth-first search: follow one route as far as it goes, then back up and try the next.
#include "algoviz/topic.h"

static void visit(AvGraph *g, AvTracer *t, int u, bool *visited, AvList *order) {
  av_enter_with(t, "visit", {"node", av_str(av_graph_label(g, u))});
  visited[u] = true;
  av_list_append(order, u);
  av_graph_set_value(g, u, av_list_size(order));
  av_graph_mark_node(g, u, "active");
  for (int k = 0; k < av_graph_degree(g, u); k++) {
    int v = av_graph_neighbor(g, u, k);
    if (!visited[v]) {
      av_graph_mark_edge(g, u, v, "tree");
      visit(g, t, v, visited, order);
    }
  }
  av_graph_mark_node(g, u, "visited");
  av_exit(t);
}

// Return the nodes that can be reached from source, in the order they were discovered.
static const int *depth_first_search(AvGraph *g, AvTracer *t, int source) {
  bool *visited = AV_NEW(bool, av_graph_size(g));
  AvList *order = av_list(t, "order", "g");
  visit(g, t, source, visited, order);
  return av_list_values(order);
}

static void run(const AvJson *input, AvTracer *t) {
  AvGraph *g = av_graph(t, "g", av_get(input, "graph"), NULL);
  depth_first_search(g, t, (int)av_get_int(input, "source"));
}

ALGOVIZ_TOPIC("graphs/depth-first-search", run);
