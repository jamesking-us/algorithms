// k-core decomposition: peel away every node with fewer than k neighbours left, for k = 1, 2, 3, ...; what survives is the k-core.
#include "algoviz/topic.h"

// Return the core number of every node: the largest k for which it belongs to the k-core.
//
// The k-core is what is left of an undirected graph after nodes with fewer than k neighbours
// are removed, again and again, until none is left.
static int *core_numbers(AvGraph *g, AvGrid *cores, AvTracer *t) {
  const int n = av_graph_size(g);
  int *degree = AV_NEW(int, n);
  for (int k = 0; k < av_graph_edge_count(g); k++) {
    AvEdge e = av_graph_edge(g, k);
    degree[e.u] += 1;
    degree[e.v] += 1;
  }
  for (int u = 0; u < n; ++u) {
    av_graph_set_value(g, u, degree[u]);
  }
  bool *removed = AV_NEW(bool, n);
  int *core = AV_NEW(int, n);
  AvQueue *peel = av_queue(t, "peel", "g");
  int remaining = n;
  int k = 0;
  bool *queued = AV_NEW(bool, n);
  while (remaining > 0) {
    k += 1;
    av_set(t, "k", av_int(k));
    for (int u = 0; u < n; ++u) queued[u] = false;
    for (int u = 0; u < n; ++u) {
      if (!removed[u] && degree[u] < k) {
        queued[u] = true;
        av_graph_mark_node(g, u, "frontier");
        av_queue_push(peel, u);
      }
    }
    while (!av_queue_empty(peel)) {
      int u = av_queue_pop(peel);
      removed[u] = true;
      remaining -= 1;
      core[u] = k - 1;  // u survived into the (k-1)-core but not into the k-core
      av_grid_set(cores, 0, u, core[u]);
      av_graph_clear_value(g, u);
      av_graph_mark_node(g, u, "visited");
      for (int i = 0; i < av_graph_degree(g, u); i++) {
        int v = av_graph_neighbor(g, u, i);
        if (!removed[v]) {
          av_graph_mark_edge(g, u, v, "rejected");
          degree[v] -= 1;
          av_graph_set_value(g, v, degree[v]);
          if (degree[v] < k && !queued[v]) {
            queued[v] = true;
            av_graph_mark_node(g, v, "frontier");
            av_queue_push(peel, v);
          }
        }
      }
    }
  }

  int innermost = 0;
  for (int u = 0; u < n; ++u) {
    if (core[u] > innermost) innermost = core[u];
  }
  av_notef(t, "The innermost core is the %d-core: every node in it has at least %d neighbours in it", innermost,
           innermost);
  for (int u = 0; u < n; ++u) {
    if (core[u] == innermost) {
      av_graph_mark_node(g, u, "target");
    }
  }
  for (int i = 0; i < av_graph_edge_count(g); i++) {
    AvEdge e = av_graph_edge(g, i);
    if (core[e.u] == innermost && core[e.v] == innermost) {
      av_graph_mark_edge(g, e.u, e.v, "target");
    }
  }
  return core;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "frontier", "To peel");
  av_legend(t, "visited", "Peeled");
  av_legend(t, "rejected", "Removed");
  av_legend(t, "target", "Innermost core");
  AvGraph *g = av_graph(t, "g", av_get(input, "graph"), NULL);
  const char **labels = AV_NEW(const char *, av_graph_size(g));
  for (int u = 0; u < av_graph_size(g); ++u) {
    labels[u] = av_graph_label(g, u);
  }
  const char *rows[] = {"core"};
  AvGrid *cores = av_table(t, "cores", rows, 1, labels, av_graph_size(g));
  core_numbers(g, cores, t);
}

ALGOVIZ_TOPIC("graphs/k-core-decomposition", run);
