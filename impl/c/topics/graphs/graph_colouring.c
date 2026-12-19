// Graph colouring: give each node the smallest colour no neighbour has, and see how much the order matters.
#include "algoviz/topic.h"

// Colour the nodes one at a time in the given order. Colours are numbered from 1.
// Returns the colour of each node. `name` labels the order on screen.
static int *greedy_colouring(AvGraph *g, AvTracer *t, const int *order, int count, const char *name) {
  int *colour = AV_NEW(int, av_graph_size(g));  // 0: not coloured yet
  int used = 0;
  // taken_by[c] == u means a neighbour of u has colour c. One array serves every node without being cleared.
  int *taken_by = AV_NEW(int, av_graph_size(g) + 2);
  for (int c = 0; c < av_graph_size(g) + 2; c++) taken_by[c] = -1;
  AvList *coloured = av_list(t, name, "g");
  for (int i = 0; i < count; i++) {
    int u = order[i];
    av_graph_mark_node(g, u, "active");
    for (int k = 0; k < av_graph_degree(g, u); k++) {
      int v = av_graph_neighbor(g, u, k);
      taken_by[colour[v]] = u;
    }
    int c = 1;
    while (taken_by[c] == u) {
      c++;
    }
    colour[u] = c;
    av_graph_set_value(g, u, c);
    av_graph_mark_node(g, u, "done");
    av_list_append(coloured, u);
    if (c > used) {
      used = c;
      av_set(t, av_format("colours, %s", name), av_int(used));
    }
  }
  return colour;
}

typedef struct {
  int degree;
  int node;
} ByDegree;

static int most_first(const void *a, const void *b) {
  return ((const ByDegree *)b)->degree - ((const ByDegree *)a)->degree;
}

// The nodes sorted by how many neighbours they have, most first. Ties keep their numbering.
static int *largest_degree_first(const AvGraph *g) {
  int n = av_graph_size(g);
  ByDegree *by_degree = AV_NEW(ByDegree, n);
  for (int u = 0; u < n; u++) by_degree[u].node = u;
  for (int k = 0; k < av_graph_edge_count(g); k++) {
    AvEdge edge = av_graph_edge(g, k);
    by_degree[edge.u].degree++;
    by_degree[edge.v].degree++;
  }
  av_sort(by_degree, n, sizeof by_degree[0], most_first);
  int *order = AV_NEW(int, n);
  for (int k = 0; k < n; k++) order[k] = by_degree[k].node;
  return order;
}

static void run(const AvJson *input, AvTracer *t) {
  AvGraph *g = av_graph(t, "g", av_get(input, "graph"), NULL);
  const AvJson *order = av_get(input, "order");
  greedy_colouring(g, t, av_as_ints(order), av_len(order), "given order");

  av_note(t, "The same graph again, this time colouring the nodes with the most neighbours first");
  for (int u = 0; u < av_graph_size(g); u++) {
    av_graph_clear_value(g, u);
    av_graph_mark_node(g, u, "idle");
  }
  greedy_colouring(g, t, largest_degree_first(g), av_graph_size(g), "degree order");
}

ALGOVIZ_TOPIC("graphs/graph-colouring", run);
