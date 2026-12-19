// Brandes' algorithm: how often each node lies on the shortest paths between two others, from one breadth-first search per node.
#include "algoviz/topic.h"

// The rows of the table.
enum { DISTANCE = 0, PATHS = 1, DEPENDENCY = 2 };

// Breadth-first search from s, then the dependency of s on every node, farthest nodes first.
static double *single_source(AvGraph *g, AvGrid *counts, AvQueue *queue, AvStack *order, int s) {
  const int n = av_graph_size(g);
  int *distance = AV_NEW(int, n);
  int *paths = AV_NEW(int, n);  // the number of shortest paths from s
  double *dependency = AV_NEW(double, n);
  AvInts *before = AV_NEW(AvInts, n);  // the nodes just before each node on its shortest paths from s
  for (int v = 0; v < n; ++v) {
    distance[v] = -1;
    av_grid_clear(counts, DISTANCE, v);
    av_grid_set(counts, PATHS, v, 0);
    av_grid_set_real(counts, DEPENDENCY, v, 0.0);
  }

  av_graph_mark_node(g, s, "pivot");
  distance[s] = 0;
  paths[s] = 1;
  av_grid_set(counts, DISTANCE, s, 0);
  av_grid_set(counts, PATHS, s, 1);
  av_queue_push(queue, s);
  while (!av_queue_empty(queue)) {
    int v = av_queue_pop(queue);
    av_stack_push(order, v);
    if (v != s) {
      av_graph_mark_node(g, v, "visited");
    }
    for (int k = 0; k < av_graph_degree(g, v); k++) {
      int w = av_graph_neighbor(g, v, k);
      if (distance[w] < 0) {
        distance[w] = distance[v] + 1;
        av_grid_set(counts, DISTANCE, w, distance[w]);
        av_graph_mark_node(g, w, "frontier");
        av_queue_push(queue, w);
      }
      if (distance[w] == distance[v] + 1) {
        paths[w] += paths[v];  // every shortest path to v, extended by the edge to w
        av_grid_set(counts, PATHS, w, paths[w]);
        av_push(&before[w], v);
        av_graph_mark_edge(g, v, w, "tree");
      }
    }
  }

  // Farthest first: when w leaves the stack, everything after it on a shortest path has been counted.
  while (!av_stack_empty(order)) {
    int w = av_stack_pop(order);
    av_grid_set_real(counts, DEPENDENCY, w, dependency[w]);
    for (int i = 0; i < before[w].len; i++) {
      int v = before[w].items[i];
      dependency[v] += (double)paths[v] / paths[w] * (1.0 + dependency[w]);
    }
    if (w != s) {
      av_graph_mark_node(g, w, "done");
    }
  }

  for (int v = 0; v < n; ++v) {
    av_graph_mark_node(g, v, "idle");
    for (int i = 0; i < before[v].len; i++) {
      av_graph_mark_edge(g, before[v].items[i], v, "idle");
    }
  }
  return dependency;
}

// Return the betweenness centrality of every node of an unweighted, undirected graph.
//
// The search from each source is shown step by step for the first `shown` sources; for the others only the totals are.
static double *betweenness(AvGraph *g, AvGrid *counts, AvTracer *t, int shown) {
  const int n = av_graph_size(g);
  double *centrality = AV_NEW(double, n);
  for (int v = 0; v < n; ++v) {
    av_graph_set_value(g, v, 0);
  }
  AvQueue *queue = av_queue(t, "queue", "g");
  AvStack *order = av_stack(t, "order", "g");
  for (int s = 0; s < n; ++s) {
    if (s == shown) {
      av_note(t, "The other sources work the same way. From here on only the totals are shown");
      for (int v = 0; v < n; ++v) {
        av_grid_clear(counts, DISTANCE, v);
        av_grid_clear(counts, PATHS, v);
        av_grid_clear(counts, DEPENDENCY, v);
      }
    }
    av_set(t, "source", av_str(av_graph_label(g, s)));
    if (s >= shown) {
      av_pause(t);
    }
    double *dependency = single_source(g, counts, queue, order, s);
    if (s >= shown) {
      av_resume(t);
    }
    for (int v = 0; v < n; ++v) {
      if (v != s && dependency[v] > 0) {
        centrality[v] += dependency[v];
        av_graph_set_value(g, v, centrality[v]);
      }
    }
  }
  // Each pair u, v was counted twice: once from u and once from v.
  for (int v = 0; v < n; ++v) {
    centrality[v] /= 2;
    av_graph_set_value(g, v, centrality[v]);
  }
  av_note(t, "Every pair was counted from both ends, so each total is halved");
  double highest = 0.0;
  for (int v = 0; v < n; ++v) {
    if (centrality[v] > highest) highest = centrality[v];
  }
  for (int v = 0; v < n; ++v) {
    if (highest > 0 && centrality[v] == highest) {
      av_graph_mark_node(g, v, "target");
    }
  }
  return centrality;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "pivot", "Source");
  av_legend(t, "target", "Most central");
  AvGraph *g = av_graph(t, "g", av_get(input, "graph"), NULL);
  const char **labels = AV_NEW(const char *, av_graph_size(g));
  for (int v = 0; v < av_graph_size(g); ++v) {
    labels[v] = av_graph_label(g, v);
  }
  const char *rows[] = {"distance", "paths", "dependency"};
  AvGrid *counts = av_table(t, "counts", rows, 3, labels, av_graph_size(g));
  betweenness(g, counts, t, (int)av_get_int(input, "shown"));
}

ALGOVIZ_TOPIC("graphs/betweenness-centrality", run);
