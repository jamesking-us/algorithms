// Graph representations: one edge list stored as an adjacency matrix and as adjacency lists.
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// One row and one column per node: matrix[u][v] is 1 when there is an edge from u to v.
TracedGrid build_matrix(const TracedGraph& g, Tracer& t) {
  const int n = g.size();
  std::vector<std::string> labels;
  for (int u = 0; u < n; u++) {
    labels.push_back(g.label(u));
  }
  TracedGrid matrix = t.table("matrix", labels, labels);
  for (int u = 0; u < n; u++) {
    for (int v = 0; v < n; v++) {
      matrix.set(u, v, 0);  // every pair of nodes gets a cell, edge or no edge
    }
  }
  return matrix;
}

// One list per node, empty to begin with: lists[u] will hold the neighbours of u.
TracedBuckets build_lists(const TracedGraph& g, Tracer& t) {
  return t.buckets("lists", g.size());
}

// Record the edge from u to v in both structures. An undirected edge is recorded both ways.
void add_edge(TracedGrid& matrix, TracedBuckets& lists, int u, int v, bool directed) {
  matrix.set(u, v, 1);
  lists.put(u, v);
  if (!directed) {
    matrix.set(v, u, 1);
    lists.put(v, u);
  }
}

// Is there an edge from u to v? One cell answers it.
bool matrix_has_edge(TracedGrid& matrix, int u, int v) {
  return matrix.get(u, v) == 1;
}

// Where v is in the list of u, or -1 if there is no edge from u to v. Scans the list.
int list_position(TracedBuckets& lists, int u, int v) {
  lists.probe(u);
  for (int i = 0; i < lists.size(u); i++) {
    if (lists.key(u, i) == v) {
      return i;
    }
  }
  return -1;
}

// The neighbours of u: every column of row u has to be read.
std::vector<int> matrix_neighbours(TracedGrid& matrix, int u) {
  std::vector<int> neighbours;
  for (int v = 0; v < matrix.cols(); v++) {
    if (matrix.get(u, v) == 1) {
      neighbours.push_back(v);
    }
  }
  return neighbours;
}

// The neighbours of u: its list is the answer.
std::vector<int> list_neighbours(TracedBuckets& lists, int u) {
  lists.probe(u);
  std::vector<int> neighbours;
  for (int i = 0; i < lists.size(u); i++) {
    neighbours.push_back(lists.key(u, i));
  }
  return neighbours;
}

// The labels of some nodes as one piece of text, for display.
std::string names(const TracedGraph& g, const std::vector<int>& nodes) {
  std::string text;
  for (int v : nodes) {
    text += (text.empty() ? "" : " ") + g.label(v);
  }
  return text.empty() ? "none" : text;
}

// Answer "is there an edge from u to v?" with each structure and show what each one read.
bool ask_edge(TracedGraph& g, TracedGrid& matrix, TracedBuckets& lists, Tracer& t, int u, int v) {
  t.set("question", "edge " + g.label(u) + " to " + g.label(v) + "?");
  g.mark_node(u, "active");
  g.mark_node(v, "target");
  bool found = matrix_has_edge(matrix, u, v);
  t.set("matrix cells read", 1);
  int position = list_position(lists, u, v);
  t.set("list entries read", position != -1 ? position + 1 : lists.size(u));
  t.set("answer", found ? "yes" : "no");
  g.mark_node(u, "idle");
  g.mark_node(v, "idle");
  return found;
}

// Answer "who are the neighbours of u?" with each structure and show what each one read.
std::vector<int> ask_neighbours(TracedGraph& g, TracedGrid& matrix, TracedBuckets& lists, Tracer& t, int u) {
  t.set("question", "neighbours of " + g.label(u) + "?");
  g.mark_node(u, "active");
  std::vector<int> from_matrix = matrix_neighbours(matrix, u);
  t.set("matrix cells read", matrix.cols());
  std::vector<int> from_lists = list_neighbours(lists, u);
  t.set("list entries read", static_cast<int>(from_lists.size()));
  for (int v : from_lists) {
    g.mark_node(v, "frontier");
  }
  t.set("answer", names(g, from_lists));
  for (int v : from_lists) {
    g.mark_node(v, "idle");
  }
  g.mark_node(u, "idle");
  return from_matrix;
}

void run(const Json& input, Tracer& t) {
  TracedGraph g = t.graph("g", input["graph"]);
  TracedGrid matrix = build_matrix(g, t);
  TracedBuckets lists = build_lists(g, t);
  for (const Edge& edge : g.edges()) {
    g.mark_edge(edge.u, edge.v, "done");
    add_edge(matrix, lists, edge.u, edge.v, g.directed());
  }
  for (const Json& query : input["edge_queries"].as_array()) {
    ask_edge(g, matrix, lists, t, static_cast<int>(query[0].as_int()), static_cast<int>(query[1].as_int()));
  }
  for (int u : input["neighbour_queries"].as_int_vector()) {
    ask_neighbours(g, matrix, lists, t, u);
  }
}

ALGOVIZ_TOPIC("graphs/graph-representations", run)

}  // namespace
