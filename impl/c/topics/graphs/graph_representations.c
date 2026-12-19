// Graph representations: one edge list stored as an adjacency matrix and as adjacency lists.
#include "algoviz/topic.h"

// One row and one column per node: matrix[u][v] is 1 when there is an edge from u to v.
static AvGrid *build_matrix(const AvGraph *g, AvTracer *t) {
  const int n = av_graph_size(g);
  const char **labels = AV_NEW(const char *, n);
  for (int u = 0; u < n; u++) {
    labels[u] = av_graph_label(g, u);
  }
  AvGrid *matrix = av_table(t, "matrix", labels, n, labels, n);
  for (int u = 0; u < n; u++) {
    for (int v = 0; v < n; v++) {
      av_grid_set(matrix, u, v, 0);  // every pair of nodes gets a cell, edge or no edge
    }
  }
  return matrix;
}

// One list per node, empty to begin with: lists[u] will hold the neighbours of u.
static AvBuckets *build_lists(const AvGraph *g, AvTracer *t) {
  return av_buckets(t, "lists", av_graph_size(g));
}

// Record the edge from u to v in both structures. An undirected edge is recorded both ways.
static void add_edge(AvGrid *matrix, AvBuckets *lists, int u, int v, bool directed) {
  av_grid_set(matrix, u, v, 1);
  av_buckets_put(lists, u, v);
  if (!directed) {
    av_grid_set(matrix, v, u, 1);
    av_buckets_put(lists, v, u);
  }
}

// Is there an edge from u to v? One cell answers it.
static bool matrix_has_edge(AvGrid *matrix, int u, int v) {
  return av_grid_get(matrix, u, v) == 1;
}

// Where v is in the list of u, or -1 if there is no edge from u to v. Scans the list.
static int list_position(AvBuckets *lists, int u, int v) {
  av_buckets_probe(lists, u);
  for (int i = 0; i < av_buckets_size(lists, u); i++) {
    if (av_buckets_key(lists, u, i) == v) {
      return i;
    }
  }
  return -1;
}

// The neighbours of u: every column of row u has to be read.
static AvInts matrix_neighbours(AvGrid *matrix, int u) {
  AvInts neighbours = {0};
  for (int v = 0; v < av_grid_cols(matrix); v++) {
    if (av_grid_get(matrix, u, v) == 1) {
      av_push(&neighbours, v);
    }
  }
  return neighbours;
}

// The neighbours of u: its list is the answer.
static AvInts list_neighbours(AvBuckets *lists, int u) {
  av_buckets_probe(lists, u);
  AvInts neighbours = {0};
  for (int i = 0; i < av_buckets_size(lists, u); i++) {
    av_push(&neighbours, av_buckets_key(lists, u, i));
  }
  return neighbours;
}

// The labels of some nodes as one piece of text, for display.
static const char *names(const AvGraph *g, const AvInts *nodes) {
  const char *text = "";
  for (int k = 0; k < nodes->len; k++) {
    text = av_format("%s%s%s", text, text[0] == '\0' ? "" : " ", av_graph_label(g, nodes->items[k]));
  }
  return text[0] == '\0' ? "none" : text;
}

// Answer "is there an edge from u to v?" with each structure and show what each one read.
static bool ask_edge(AvGraph *g, AvGrid *matrix, AvBuckets *lists, AvTracer *t, int u, int v) {
  av_set(t, "question", av_str(av_format("edge %s to %s?", av_graph_label(g, u), av_graph_label(g, v))));
  av_graph_mark_node(g, u, "active");
  av_graph_mark_node(g, v, "target");
  bool found = matrix_has_edge(matrix, u, v);
  av_set(t, "matrix cells read", av_int(1));
  int position = list_position(lists, u, v);
  av_set(t, "list entries read", av_int(position != -1 ? position + 1 : av_buckets_size(lists, u)));
  av_set(t, "answer", av_str(found ? "yes" : "no"));
  av_graph_mark_node(g, u, "idle");
  av_graph_mark_node(g, v, "idle");
  return found;
}

// Answer "who are the neighbours of u?" with each structure and show what each one read.
static AvInts ask_neighbours(AvGraph *g, AvGrid *matrix, AvBuckets *lists, AvTracer *t, int u) {
  av_set(t, "question", av_str(av_format("neighbours of %s?", av_graph_label(g, u))));
  av_graph_mark_node(g, u, "active");
  AvInts from_matrix = matrix_neighbours(matrix, u);
  av_set(t, "matrix cells read", av_int(av_grid_cols(matrix)));
  AvInts from_lists = list_neighbours(lists, u);
  av_set(t, "list entries read", av_int(from_lists.len));
  for (int k = 0; k < from_lists.len; k++) {
    av_graph_mark_node(g, from_lists.items[k], "frontier");
  }
  av_set(t, "answer", av_str(names(g, &from_lists)));
  for (int k = 0; k < from_lists.len; k++) {
    av_graph_mark_node(g, from_lists.items[k], "idle");
  }
  av_graph_mark_node(g, u, "idle");
  return from_matrix;
}

static void run(const AvJson *input, AvTracer *t) {
  AvGraph *g = av_graph(t, "g", av_get(input, "graph"), NULL);
  AvGrid *matrix = build_matrix(g, t);
  AvBuckets *lists = build_lists(g, t);
  for (int k = 0; k < av_graph_edge_count(g); k++) {
    AvEdge edge = av_graph_edge(g, k);
    av_graph_mark_edge(g, edge.u, edge.v, "done");
    add_edge(matrix, lists, edge.u, edge.v, av_graph_directed(g));
  }
  const AvJson *edge_queries = av_get(input, "edge_queries");
  for (int k = 0; k < av_len(edge_queries); k++) {
    const AvJson *query = av_at(edge_queries, k);
    ask_edge(g, matrix, lists, t, (int)av_at_int(query, 0), (int)av_at_int(query, 1));
  }
  const AvJson *neighbour_queries = av_get(input, "neighbour_queries");
  for (int k = 0; k < av_len(neighbour_queries); k++) {
    ask_neighbours(g, matrix, lists, t, (int)av_at_int(neighbour_queries, k));
  }
}

ALGOVIZ_TOPIC("graphs/graph-representations", run);
