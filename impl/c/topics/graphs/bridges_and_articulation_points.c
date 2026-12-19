// Bridges and articulation points: one depth-first search finds every edge and node the graph cannot lose.
#include "algoviz/topic.h"

enum { DISC = 0, LOW = 1 };  // the two rows of the table

typedef struct {
  int u;
  int v;
} Pair;
typedef AV_VEC(Pair) Pairs;

// A depth-first search that numbers nodes as it discovers them and tracks how high each subtree can climb.
typedef struct {
  AvGraph *g;
  AvTracer *t;
  AvGrid *times;
  int *disc;  // when each node was discovered, counting from 1; 0: not yet
  int *low;   // the earliest node its subtree reaches with at most one edge that leaves the tree
  int clock;
  Pairs bridges;
  bool *is_cut;
} Search;

static Search make_search(AvGraph *g, AvTracer *t) {
  int n = av_graph_size(g);
  const char **labels = AV_NEW(const char *, n);
  for (int u = 0; u < n; u++) {
    labels[u] = av_graph_label(g, u);
  }
  static const char *const rows[] = {"disc", "low"};
  Search search = {g, t, av_table(t, "times", rows, 2, labels, n), AV_NEW(int, n), AV_NEW(int, n), 0, {0},
                   AV_NEW(bool, n)};
  return search;
}

static void set_low(Search *s, int u, int time) {
  s->low[u] = time;
  av_grid_set(s->times, LOW, u, time);
  av_graph_set_value(s->g, u, time);
}

static void mark_cut(Search *s, int u) {
  s->is_cut[u] = true;
  av_graph_mark_node(s->g, u, "target");
  int count = 0;
  for (int v = 0; v < av_graph_size(s->g); v++) {
    if (s->is_cut[v]) count++;
  }
  av_set(s->t, "cut vertices", av_int(count));
}

static void found_bridge(Search *s, int u, int v) {
  AvGraph *g = s->g;
  av_notef(s->t, "low[%s] = %d > disc[%s] = %d: nothing under %s reaches %s or higher, so %s – %s is a bridge",
           av_graph_label(g, v), s->low[v], av_graph_label(g, u), s->disc[u], av_graph_label(g, v), av_graph_label(g, u),
           av_graph_label(g, u), av_graph_label(g, v));
  av_push(&s->bridges, (Pair){u, v});
  av_graph_mark_edge(g, u, v, "target");
  av_set(s->t, "bridges", av_int(s->bridges.len));
}

static void found_cut(Search *s, int u, int v) {
  AvGraph *g = s->g;
  av_notef(s->t, "low[%s] = %d ≥ disc[%s] = %d: everything under %s hangs on %s, so %s is a cut vertex",
           av_graph_label(g, v), s->low[v], av_graph_label(g, u), s->disc[u], av_graph_label(g, v), av_graph_label(g, u),
           av_graph_label(g, u));
  mark_cut(s, u);
}

static void found_root_cut(Search *s, int u) {
  const char *label = av_graph_label(s->g, u);
  av_notef(s->t, "%s is where the search began and it has a second subtree: only %s joins the two, so it is a cut vertex",
           label, label);
  mark_cut(s, u);
}

// Explore everything reachable from u that is not discovered yet. `parent` is -1 at a root.
static void visit(Search *s, int u, int parent) {
  AvGraph *g = s->g;
  av_enter_with(s->t, "visit", {"node", av_str(av_graph_label(g, u))});
  s->clock++;
  s->disc[u] = s->clock;
  av_grid_set(s->times, DISC, u, s->clock);
  set_low(s, u, s->clock);
  av_graph_mark_node(g, u, "active");
  int children = 0;
  for (int k = 0; k < av_graph_degree(g, u); k++) {
    int v = av_graph_neighbor(g, u, k);
    if (v == parent) {
      continue;  // the edge we came down
    }
    if (s->disc[v] == 0) {
      children++;
      if (parent == -1 && children == 2) {
        found_root_cut(s, u);
      }
      av_graph_mark_edge(g, u, v, "tree");
      visit(s, v, u);
      if (s->low[v] < s->low[u]) {
        set_low(s, u, s->low[v]);  // whatever v's subtree reaches, u's subtree reaches too
      }
      if (s->low[v] > s->disc[u]) {
        found_bridge(s, u, v);
      }
      if (parent != -1 && s->low[v] >= s->disc[u] && !s->is_cut[u]) {
        found_cut(s, u, v);
      }
    } else if (s->disc[v] < s->disc[u]) {
      av_graph_mark_edge(g, u, v, "rejected");  // an edge back up to an ancestor: it closes a cycle
      if (s->disc[v] < s->low[u]) {
        set_low(s, u, s->disc[v]);
      }
    }
  }
  if (!s->is_cut[u]) {
    av_graph_mark_node(g, u, "visited");
  }
  av_exit(s->t);
}

typedef struct {
  Pairs bridges;  // (parent, child), in the order they are proved
  AvInts cut_vertices;
} Result;

// Return the bridges and the cut vertices of an undirected graph.
static Result bridges_and_articulation_points(AvGraph *g, AvTracer *t) {
  Search search = make_search(g, t);
  av_set(t, "bridges", av_int(0));
  av_set(t, "cut vertices", av_int(0));
  for (int start = 0; start < av_graph_size(g); start++) {
    if (search.disc[start] == 0) {
      visit(&search, start, -1);
    }
  }
  Result result = {search.bridges, {0}};
  for (int u = 0; u < av_graph_size(g); u++) {
    if (search.is_cut[u]) {
      av_push(&result.cut_vertices, u);
    }
  }
  return result;
}

static void run(const AvJson *input, AvTracer *t) {
  AvGraph *g = av_graph(t, "g", av_get(input, "graph"), NULL);
  bridges_and_articulation_points(g, t);
}

ALGOVIZ_TOPIC("graphs/bridges-and-articulation-points", run);
