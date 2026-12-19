// Chu-Liu/Edmonds: the cheapest set of edges that reaches every node from a root, by choosing and contracting cycles.
#include "algoviz/topic.h"

// An edge of a contracted graph: one of the original edges, with its ends as numbered in that graph.
typedef struct {
  int u;
  int v;
  int w;
  int k;  // the original edge
} LevelEdge;

typedef AV_VEC(LevelEdge) LevelEdges;

// A directed weighted graph, the root, and what the contractions have done to it so far.
// An edge of a contracted graph is still one of the original edges, with its ends renamed:
// a node made by contracting a cycle gets a new number from n upwards.
typedef struct {
  AvGraph *g;
  AvTracer *t;
  int root;
  int edges;
  int *tail;
  int *head;
  int *original;
  const char **state;          // how each edge is marked
  AV_VEC(AvInts) members;      // the original nodes inside each node, contracted ones included
  int *taken;                  // how much has been taken off every edge into each original node
  int contractions;
} Arborescence;

static Arborescence new_arborescence(AvGraph *g, AvTracer *t, int root) {
  Arborescence a = {0};
  a.g = g;
  a.t = t;
  a.root = root;
  a.taken = AV_NEW(int, av_graph_size(g));
  a.edges = av_graph_edge_count(g);
  a.tail = AV_NEW(int, a.edges);
  a.head = AV_NEW(int, a.edges);
  a.original = AV_NEW(int, a.edges);
  a.state = AV_NEW(const char *, a.edges);
  for (int k = 0; k < a.edges; k++) {
    AvEdge edge = av_graph_edge(g, k);
    a.tail[k] = edge.u;
    a.head[k] = edge.v;
    a.original[k] = (int)edge.weight;
    a.state[k] = "idle";
  }
  for (int u = 0; u < av_graph_size(g); u++) {
    AvInts single = {0};
    av_push(&single, u);
    av_push(&a.members, single);
  }
  return a;
}

static void paint(Arborescence *a, int k, const char *to) {
  if (strcmp(a->state[k], to) != 0) {
    a->state[k] = to;
    av_graph_mark_edge(a->g, a->tail[k], a->head[k], to);
  }
}

static int compare_ints(const void *x, const void *y) {
  int p = *(const int *)x;
  int q = *(const int *)y;
  return (p > q) - (p < q);
}

static const char *names(const Arborescence *a, const AvInts *members) {
  AvInts group = av_ints_copy(members);
  av_sort(group.items, group.len, sizeof group.items[0], compare_ints);
  const char *text = av_graph_label(a->g, group.items[0]);
  for (int i = 1; i < group.len; i++) {
    text = av_format("%s%s%s", text, i + 1 == group.len ? " and " : ", ", av_graph_label(a->g, group.items[i]));
  }
  return text;
}

// Follow each node's chosen edge backwards. Return the nodes of the first cycle met, in edge order, or nothing.
static AvInts find_cycle(const Arborescence *a, const AvInts *nodes, const int *parent) {
  int *walk = AV_NEW(int, a->members.len);  // which walk first reached each node
  for (int v = 0; v < a->members.len; v++) walk[v] = -1;
  for (int number = 0; number < nodes->len; number++) {
    int v = nodes->items[number];
    while (v != a->root && walk[v] == -1) {
      walk[v] = number;
      v = parent[v];
    }
    if (v != a->root && walk[v] == number) {
      AvInts cycle = {0};
      av_push(&cycle, v);
      for (int u = parent[v]; u != v; u = parent[u]) {
        av_push(&cycle, u);
      }
      for (int i = 0, j = cycle.len - 1; i < j; i++, j--) {
        int swap = cycle.items[i];
        cycle.items[i] = cycle.items[j];
        cycle.items[j] = swap;
      }
      return cycle;
    }
  }
  return (AvInts){0};
}

// The original edges of a cheapest arborescence of this graph, or NULL if some node cannot be reached.
static AvInts *solve(Arborescence *a, const AvInts *nodes, const LevelEdges *edges, int depth) {
  AvGraph *g = a->g;
  AvTracer *t = a->t;
  av_enter_with(t, "solve", {"depth", av_int(depth)}, {"nodes", av_int(nodes->len)});
  // Every node but the root takes its cheapest incoming edge (the first, if several tie).
  int *cheapest = AV_NEW(int, a->members.len);  // an index into `edges`
  for (int v = 0; v < a->members.len; v++) cheapest[v] = -1;
  for (int i = 0; i < edges->len; i++) {
    const LevelEdge e = edges->items[i];
    if (e.v != a->root) {
      av_graph_inspect(g, a->tail[e.k], a->head[e.k]);
      if (cheapest[e.v] == -1 || e.w < edges->items[cheapest[e.v]].w) {
        cheapest[e.v] = i;
      }
    }
  }
  for (int i = 0; i < nodes->len; i++) {
    int v = nodes->items[i];
    if (v == a->root) {
      continue;
    }
    if (cheapest[v] == -1) {
      av_notef(t, "No edge leads into %s from anywhere else, so the root cannot reach it", names(a, &a->members.items[v]));
      for (int j = 0; j < a->members.items[v].len; j++) {
        av_graph_mark_node(g, a->members.items[v].items[j], "rejected");
      }
      av_exit(t);
      return NULL;
    }
    paint(a, edges->items[cheapest[v]].k, "frontier");
  }

  int *parent = AV_NEW(int, a->members.len);
  for (int v = 0; v < a->members.len; v++) parent[v] = -1;
  for (int i = 0; i < nodes->len; i++) {
    int v = nodes->items[i];
    if (v != a->root) {
      parent[v] = edges->items[cheapest[v]].u;
    }
  }
  AvInts cycle = find_cycle(a, nodes, parent);
  if (cycle.len == 0) {
    av_exit(t);
    AvInts *chosen = AV_NEW(AvInts, 1);
    for (int i = 0; i < nodes->len; i++) {
      int v = nodes->items[i];
      if (v != a->root) {
        av_push(chosen, edges->items[cheapest[v]].k);
      }
    }
    return chosen;
  }

  // Contract the cycle into one new node. An edge entering the cycle at v now costs what it
  // would add to the cycle: its weight less the weight of v's own choice, which it replaces.
  bool *inside = AV_NEW(bool, a->members.len + 1);
  AvInts group = {0};
  for (int i = 0; i < cycle.len; i++) {
    int v = cycle.items[i];
    inside[v] = true;
    for (int j = 0; j < a->members.items[v].len; j++) av_push(&group, a->members.items[v].items[j]);
  }
  av_notef(t, "The cheapest edges into %s form a cycle: contract it into one node", names(a, &group));
  for (int i = 0; i < cycle.len; i++) {
    paint(a, edges->items[cheapest[cycle.items[i]]].k, "active");
  }
  const int merged = a->members.len;
  av_push(&a->members, av_ints_copy(&group));
  a->contractions++;
  LevelEdges contracted = {0};
  for (int i = 0; i < edges->len; i++) {
    const LevelEdge e = edges->items[i];
    if (inside[e.u] && inside[e.v]) {
      if (strcmp(a->state[e.k], "active") != 0) {
        paint(a, e.k, "rejected");  // inside the cycle: it can never be needed
      }
    } else if (inside[e.v]) {
      int reduced = e.w - edges->items[cheapest[e.v]].w;
      if (reduced != e.w) {
        av_graph_set_weight(g, a->tail[e.k], a->head[e.k], reduced);
      }
      av_push(&contracted, (LevelEdge){e.u, merged, reduced, e.k});
    } else if (inside[e.u]) {
      av_push(&contracted, (LevelEdge){merged, e.v, e.w, e.k});
    } else {
      av_push(&contracted, e);
    }
  }
  for (int i = 0; i < cycle.len; i++) {
    int v = cycle.items[i];
    for (int j = 0; j < a->members.items[v].len; j++) {
      int x = a->members.items[v].items[j];
      a->taken[x] += edges->items[cheapest[v]].w;
      av_graph_set_value(g, x, a->taken[x]);
    }
  }
  AvInts rest = {0};
  for (int i = 0; i < nodes->len; i++) {
    int v = nodes->items[i];
    if (!inside[v]) {
      av_push(&rest, v);
    }
  }
  av_push(&rest, merged);

  AvInts *chosen = solve(a, &rest, &contracted, depth + 1);
  if (!chosen) {
    av_exit(t);
    return NULL;
  }
  // Expand: exactly one chosen edge enters the cycle. At the node where it enters, it
  // replaces that node's own choice; every other edge of the cycle stays.
  int *head_here = AV_NEW(int, a->edges);
  for (int k = 0; k < a->edges; k++) head_here[k] = -1;
  for (int i = 0; i < edges->len; i++) {
    head_here[edges->items[i].k] = edges->items[i].v;
  }
  int entry = -1;
  for (int i = 0; i < chosen->len; i++) {
    if (inside[head_here[chosen->items[i]]]) {
      entry = chosen->items[i];
      break;
    }
  }
  int dropped = edges->items[cheapest[head_here[entry]]].k;
  av_notef(t, "Expand %s: %s → %s enters it, so %s → %s leaves the cycle", names(a, &group),
           av_graph_label(g, a->tail[entry]), av_graph_label(g, a->head[entry]), av_graph_label(g, a->tail[dropped]),
           av_graph_label(g, a->head[dropped]));
  paint(a, dropped, "rejected");
  av_exit(t);
  for (int i = 0; i < cycle.len; i++) {
    int v = cycle.items[i];
    if (edges->items[cheapest[v]].k != dropped) {
      av_push(chosen, edges->items[cheapest[v]].k);
    }
  }
  return chosen;
}

typedef struct {
  AvInts *chosen;    // the edges of a cheapest arborescence, in input order, if there is one
  int contractions;  // how many cycles were contracted
} Result;

static Result min_arborescence(AvGraph *g, AvTracer *t, int root) {
  Arborescence a = new_arborescence(g, t, root);
  av_graph_mark_node(g, root, "pivot");
  LevelEdges edges = {0};
  for (int k = 0; k < a.edges; k++) {
    av_push(&edges, (LevelEdge){a.tail[k], a.head[k], a.original[k], k});
  }
  AvInts nodes = {0};
  for (int u = 0; u < av_graph_size(g); u++) {
    av_push(&nodes, u);
  }
  AvInts *chosen = solve(&a, &nodes, &edges, 0);
  if (!chosen) {
    return (Result){NULL, a.contractions};
  }

  // Show the answer on the original weights.
  for (int u = 0; u < av_graph_size(g); u++) {
    if (a.taken[u] > 0) {
      av_graph_clear_value(g, u);
    }
  }
  for (int k = 0; k < a.edges; k++) {
    if ((int)av_graph_weight(g, a.tail[k], a.head[k]) != a.original[k]) {
      av_graph_set_weight(g, a.tail[k], a.head[k], a.original[k]);
    }
  }
  bool *in_answer = AV_NEW(bool, a.edges);
  int total = 0;
  for (int i = 0; i < chosen->len; i++) {
    int k = chosen->items[i];
    in_answer[k] = true;
    total += a.original[k];
  }
  for (int k = 0; k < a.edges; k++) {
    if (in_answer[k]) {
      paint(&a, k, "tree");
    } else if (strcmp(a.state[k], "rejected") != 0) {
      paint(&a, k, "idle");
    }
  }
  av_set(t, "total weight", av_int(total));
  av_sort(chosen->items, chosen->len, sizeof chosen->items[0], compare_ints);
  return (Result){chosen, a.contractions};
}

static void run(const AvJson *input, AvTracer *t) {
  AvGraph *g = av_graph(t, "g", av_get(input, "graph"), NULL);
  min_arborescence(g, t, (int)av_get_int(input, "root"));
}

ALGOVIZ_TOPIC("graphs/chu-liu-edmonds", run);
