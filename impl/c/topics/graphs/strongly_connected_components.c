// Strongly connected components (Kosaraju's algorithm): two depth-first passes.
#include "algoviz/topic.h"

// First pass: ordinary depth-first search that stacks each node at the moment it finishes.
static void explore(AvGraph *g, AvTracer *t, int u, bool *visited, AvStack *finished) {
  av_enter_with(t, "explore", {"node", av_str(av_graph_label(g, u))});
  visited[u] = true;
  av_graph_mark_node(g, u, "active");
  for (int k = 0; k < av_graph_degree(g, u); k++) {
    int v = av_graph_neighbor(g, u, k);
    if (!visited[v]) {
      explore(g, t, v, visited, finished);
    }
  }
  av_graph_mark_node(g, u, "visited");
  av_stack_push(finished, u);
  av_exit(t);
}

// Second pass: walk edges backwards from u, gathering every unassigned node that can reach it.
static void collect(AvGraph *g, AvTracer *t, int u, int number, const AvInts *incoming, int *component) {
  av_enter_with(t, "collect", {"node", av_str(av_graph_label(g, u))});
  component[u] = number;
  av_graph_set_value(g, u, number);
  av_graph_mark_node(g, u, "done");
  for (int k = 0; k < incoming[u].len; k++) {
    int p = incoming[u].items[k];
    av_graph_inspect(g, p, u);
    if (component[p] == 0) {
      av_graph_mark_edge(g, p, u, "tree");
      collect(g, t, p, number, incoming, component);
    } else if (component[p] != number) {
      av_graph_mark_edge(g, p, u, "rejected");  // p is in an earlier component: this edge runs between two
    }
  }
  av_exit(t);
}

// Return the component number of each node. Components are numbered from 1 as they are found.
static int *strongly_connected_components(AvGraph *g, AvTracer *t) {
  AvInts *incoming = AV_NEW(AvInts, av_graph_size(g));  // the graph with every edge reversed
  for (int k = 0; k < av_graph_edge_count(g); k++) {
    AvEdge edge = av_graph_edge(g, k);
    av_push(&incoming[edge.v], edge.u);
  }
  AvStack *finished = av_stack(t, "finished", "g");

  av_set(t, "pass", av_int(1));
  bool *visited = AV_NEW(bool, av_graph_size(g));
  for (int start = 0; start < av_graph_size(g); ++start) {
    if (!visited[start]) {
      explore(g, t, start, visited, finished);
    }
  }

  av_set(t, "pass", av_int(2));
  int *component = AV_NEW(int, av_graph_size(g));  // 0 means not assigned yet
  int count = 0;
  while (!av_stack_empty(finished)) {
    int root = av_stack_pop(finished);
    if (component[root] == 0) {
      ++count;
      av_set(t, "components", av_int(count));
      collect(g, t, root, count, incoming, component);
    }
  }
  return component;
}

static void run(const AvJson *input, AvTracer *t) {
  AvGraph *g = av_graph(t, "g", av_get(input, "graph"), NULL);
  strongly_connected_components(g, t);
}

ALGOVIZ_TOPIC("graphs/strongly-connected-components", run);
