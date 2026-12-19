// 2-SAT: decide whether clauses of two literals can all hold at once, from the strongly connected components of the implication graph.
#include <stdlib.h>

#include "algoviz/topic.h"

// Literal +i (variable i is true) is node 2(i - 1); literal -i (it is false) is the node after it.
static int node(int literal) { return 2 * (abs(literal) - 1) + (literal < 0 ? 1 : 0); }

// The edges of the implication graph: a clause (a or b) means "not a implies b" and "not b implies a".
static AvJson *implications(const AvJson *clauses) {
  AvJson *edges = av_json_array();
  for (int k = 0; k < av_len(clauses); k++) {
    const AvJson *clause = av_at(clauses, k);
    int a = (int)av_at_int(clause, 0);
    int b = (int)av_at_int(clause, 1);
    av_json_push(edges, av_int_list(((int[]){node(-a), node(b)}), 2));
    if (a != b) {
      av_json_push(edges, av_int_list(((int[]){node(-b), node(a)}), 2));
    }
  }
  return edges;
}

// First pass: depth-first search that stacks each node at the moment it finishes.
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
    }
  }
  av_exit(t);
}

// Kosaraju's algorithm. Returns each node's component, numbered from 1 in topological order.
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

// Return a value for each variable that makes every clause true, or NULL if there is none.
// Node 2i of g is variable i, node 2i + 1 its negation, and every edge is an implication.
static bool *satisfy(AvGraph *g, AvTracer *t) {
  int *component = strongly_connected_components(g, t);
  bool *values = AV_NEW(bool, av_graph_size(g) / 2);
  for (int i = 0; i < av_graph_size(g) / 2; ++i) {
    int x = 2 * i;
    int not_x = 2 * i + 1;
    if (component[x] == component[not_x]) {
      av_graph_mark_node(g, x, "rejected");
      av_graph_mark_node(g, not_x, "rejected");
      av_notef(t, "%s and %s are in one component, so each implies the other: no values work", av_graph_label(g, x),
               av_graph_label(g, not_x));
      return NULL;
    }
    // Components are numbered in topological order. Make true the literal whose component comes later:
    // nothing it leads to can lead back to its negation.
    bool value = component[x] > component[not_x];
    av_graph_mark_node(g, value ? x : not_x, "path");
    av_graph_mark_node(g, value ? not_x : x, "rejected");
    av_set(t, av_graph_label(g, x), av_str(value ? "true" : "false"));
    values[i] = value;
  }
  return values;
}

// The clauses written out, such as "(x1 ∨ ¬x2) ∧ (x2 ∨ x3)".
static const char *formula(const AvJson *literals, const AvJson *clauses) {
  const char *text = "";
  for (int k = 0; k < av_len(clauses); k++) {
    const AvJson *clause = av_at(clauses, k);
    const char *a = av_get_str(av_at(literals, node((int)av_at_int(clause, 0))), "label");
    const char *b = av_get_str(av_at(literals, node((int)av_at_int(clause, 1))), "label");
    text = av_format("%s%s%s ∨ %s)", text, text[0] == '\0' ? "(" : " ∧ (", a, b);
  }
  return text;
}

static void run(const AvJson *input, AvTracer *t) {
  const AvJson *literals = av_get(input, "literals");
  const AvJson *clauses = av_get(input, "clauses");
  av_set(t, "formula", av_str(formula(literals, clauses)));
  AvJson *spec = av_json_object();
  av_json_put(spec, "directed", av_bool(true));
  av_json_put(spec, "nodes", av_json(literals));
  av_json_put(spec, "edges", av_json(implications(clauses)));
  AvGraph *g = av_graph(t, "g", spec, NULL);
  satisfy(g, t);
}

ALGOVIZ_TOPIC("graphs/two-sat", run);
