// Deadlock detection: when every resource has a single instance, the processes are deadlocked
// exactly when the wait-for graph has a cycle. Build that graph from the resource-allocation graph,
// then search it depth first for a cycle.
#include "algoviz/topic.h"

typedef enum { UNSEEN, ON_PATH, FINISHED } State;

typedef struct {
  int p, q;
} Pair;
typedef AV_VEC(Pair) Pairs;

static int pair_index(const Pairs *edges, int p, int q) {
  for (int k = 0; k < edges->len; k++) {
    if (edges->items[k].p == p && edges->items[k].q == q) return k;
  }
  return -1;
}

// In the resource-allocation graph an edge P -> R is a request and R -> Q an assignment.
// P waits for Q when it requests a resource that Q holds. Fill the wait-for edges and, for
// each, the resource it goes through.
static void wait_for_edges(AvGraph *rag, int processes, Pairs *edges, AvInts *via) {
  for (int p = 0; p < processes; p++) {
    for (int i = 0; i < av_graph_degree(rag, p); i++) {  // p requests r
      const int r = av_graph_neighbor(rag, p, i);
      for (int j = 0; j < av_graph_degree(rag, r); j++) {  // r is held by q
        const int q = av_graph_neighbor(rag, r, j);
        if (pair_index(edges, p, q) < 0) {
          av_push(edges, (Pair){p, q});
          av_push(via, r);
        }
      }
    }
  }
}

// The cycle is the path from v down to u, followed by the edge u -> v.
static void record_cycle(AvGraph *g, int u, int v, const int *parent, AvList *cycle) {
  AvInts nodes = {0};
  av_push(&nodes, u);
  while (av_last(&nodes) != v) {
    const int next = parent[av_last(&nodes)];
    av_push(&nodes, next);
  }
  for (int i = 0, j = nodes.len - 1; i < j; i++, j--) {
    const int tmp = nodes.items[i];
    nodes.items[i] = nodes.items[j];
    nodes.items[j] = tmp;
  }
  for (int k = 0; k < nodes.len; k++) {
    av_list_append(cycle, nodes.items[k]);
    av_graph_mark_node(g, nodes.items[k], "path");
    av_graph_mark_edge(g, nodes.items[k], nodes.items[(k + 1) % nodes.len], "path");
  }
}

// Follow everything u waits for. Return true as soon as a cycle has been found.
static bool visit(AvGraph *g, AvTracer *t, int u, State *state, int *parent, AvList *cycle) {
  av_enter_with(t, "visit", {"process", av_str(av_graph_label(g, u))});
  state[u] = ON_PATH;
  av_graph_mark_node(g, u, "active");
  bool found = false;
  for (int k = 0; k < av_graph_degree(g, u); k++) {
    const int v = av_graph_neighbor(g, u, k);
    if (state[v] == ON_PATH) {
      record_cycle(g, u, v, parent, cycle);  // v waits, through the path, for u, and u waits for v
      found = true;
    } else if (state[v] == UNSEEN) {
      parent[v] = u;
      av_graph_mark_edge(g, u, v, "tree");
      found = visit(g, t, v, state, parent, cycle);
    } else {
      av_graph_mark_edge(g, u, v, "rejected");  // v is finished: nothing it waits for leads back here
    }
    if (found) break;
  }
  if (!found) {
    state[u] = FINISHED;
    av_graph_mark_node(g, u, "visited");
  }
  av_exit(t);
  return found;
}

// Return the processes on one cycle of the wait-for graph, in the order they wait for one
// another, or an empty list if there is no cycle.
static AvList *find_deadlock(AvGraph *g, AvTracer *t) {
  State *state = AV_NEW(State, av_graph_size(g));
  int *parent = AV_NEW(int, av_graph_size(g));
  for (int k = 0; k < av_graph_size(g); k++) {
    state[k] = UNSEEN;
    parent[k] = -1;
  }
  AvList *cycle = av_list(t, "deadlocked", "wait-for");
  for (int start = 0; start < av_graph_size(g); ++start) {
    if (state[start] == UNSEEN && visit(g, t, start, state, parent, cycle)) break;
  }
  return cycle;
}

// Detect a deadlock among the first `processes` nodes of the resource-allocation graph.
static void detect(const AvJson *graph, int processes, AvTracer *t) {
  AvGraph *rag = av_graph(t, "resources", graph, NULL);
  Pairs edges = {0};
  AvInts via = {0};
  wait_for_edges(rag, processes, &edges, &via);
  const AvJson *all = av_get(graph, "nodes");
  AvJson *spec = av_json_object();
  av_json_put(spec, "directed", av_bool(true));
  AvJson *nodes = av_json_put(spec, "nodes", av_json(av_json_array()));
  for (int k = 0; k < processes; k++) av_json_push(nodes, av_json(av_at(all, k)));
  AvJson *edge_list = av_json_put(spec, "edges", av_json(av_json_array()));
  for (int k = 0; k < edges.len; k++) {
    const int pq[] = {edges.items[k].p, edges.items[k].q};
    av_json_push(edge_list, av_int_list(pq, 2));
  }
  AvGraph *wait_for = av_graph(t, "wait-for", spec, NULL);
  AvList *found = find_deadlock(wait_for, t);
  const int n = av_list_size(found);
  const int *cycle = av_list_values(found);
  if (n == 0) {
    av_note(t, "Every process finished without waiting, through others, for itself: no deadlock");
    return;
  }
  const char *names = "";
  for (int k = 0; k < n; k++) names = av_format("%s%s%s", names, k == 0 ? "" : ", ", av_graph_label(wait_for, cycle[k]));
  av_notef(t, "%s wait for one another in a circle: they are deadlocked", names);
  for (int k = 0; k < n; k++) {
    const int p = cycle[k];
    const int q = cycle[(k + 1) % n];
    const int r = via.items[pair_index(&edges, p, q)];
    av_graph_mark_node(rag, p, "path");
    av_graph_mark_node(rag, r, "path");
    av_graph_mark_edge(rag, p, r, "path");
    av_graph_mark_edge(rag, r, q, "path");
  }
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "path", "Deadlocked");
  detect(av_get(input, "graph"), (int)av_get_int(input, "processes"), t);
}

ALGOVIZ_TOPIC("systems/deadlock-detection", run);
