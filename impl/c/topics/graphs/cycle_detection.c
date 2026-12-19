// Cycle detection in a directed graph: depth-first search that watches its own path.
#include "algoviz/topic.h"

typedef enum { UNSEEN, ON_PATH, FINISHED } State;

// The cycle is the path from v down to u, followed by the edge u -> v.
static void record_cycle(AvGraph *g, int u, int v, const int *parent, AvList *cycle) {
  AvInts nodes = {0};
  av_push(&nodes, u);
  while (av_last(&nodes) != v) {
    int next = parent[av_last(&nodes)];
    av_push(&nodes, next);
  }
  for (int i = 0, j = nodes.len - 1; i < j; i++, j--) {
    int swap = nodes.items[i];
    nodes.items[i] = nodes.items[j];
    nodes.items[j] = swap;
  }
  for (int k = 0; k < nodes.len; ++k) {
    av_list_append(cycle, nodes.items[k]);
    av_graph_mark_node(g, nodes.items[k], "path");
    av_graph_mark_edge(g, nodes.items[k], nodes.items[(k + 1) % nodes.len], "path");
  }
}

// Explore everything reachable from u. Return true as soon as a cycle has been found.
static bool visit(AvGraph *g, AvTracer *t, int u, State *state, int *parent, AvList *cycle) {
  av_enter_with(t, "visit", {"node", av_str(av_graph_label(g, u))});
  state[u] = ON_PATH;
  av_graph_mark_node(g, u, "active");
  bool found = false;
  for (int k = 0; k < av_graph_degree(g, u); k++) {
    int v = av_graph_neighbor(g, u, k);
    if (state[v] == ON_PATH) {
      record_cycle(g, u, v, parent, cycle);  // v leads to u, and u -> v closes the loop
      found = true;
    } else if (state[v] == UNSEEN) {
      parent[v] = u;
      av_graph_mark_edge(g, u, v, "tree");
      found = visit(g, t, v, state, parent, cycle);
    } else {
      av_graph_mark_edge(g, u, v, "rejected");  // v is finished: nothing beyond it leads back here
    }
    if (found) {
      break;
    }
  }
  if (!found) {
    state[u] = FINISHED;
    av_graph_mark_node(g, u, "visited");
  }
  av_exit(t);
  return found;
}

// Return the nodes of one cycle, in the order the edges run, or an empty list if there is none.
static const int *find_cycle(AvGraph *g, AvTracer *t) {
  State *state = AV_NEW(State, av_graph_size(g));
  int *parent = AV_NEW(int, av_graph_size(g));
  for (int v = 0; v < av_graph_size(g); v++) {
    state[v] = UNSEEN;
    parent[v] = -1;
  }
  AvList *cycle = av_list(t, "cycle", "g");

  for (int start = 0; start < av_graph_size(g); ++start) {
    if (state[start] == UNSEEN && visit(g, t, start, state, parent, cycle)) {
      break;
    }
  }
  if (av_list_empty(cycle)) {
    av_note(t, "Every node finished without an edge back to the current path: no cycle");
  }
  return av_list_values(cycle);
}

static void run(const AvJson *input, AvTracer *t) {
  AvGraph *g = av_graph(t, "g", av_get(input, "graph"), NULL);
  find_cycle(g, t);
}

ALGOVIZ_TOPIC("graphs/cycle-detection", run);
