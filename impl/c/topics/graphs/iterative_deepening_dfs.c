// Iterative deepening depth-first search: depth-limited searches with limits 0, 1, 2, ... until one finds the target.
#include "algoviz/topic.h"

// Depth-limited searches from one source. Each remembers only the path it is on.
typedef struct {
  int total;
  AvInts path;  // filled in backwards once the target is found
  bool cut_off;
  AvGraph *g;
  AvTracer *t;
  int target;
  AvInts *beyond;
  bool *on_path;
  int *visits;     // how often each node has been visited, over all rounds
  AvInts touched;  // the nodes marked in this round
} Deepening;

static Deepening make_deepening(AvGraph *g, AvTracer *t, int target) {
  int n = av_graph_size(g);
  Deepening d = {0, {0}, false, g, t, target, AV_NEW(AvInts, n), AV_NEW(bool, n), AV_NEW(int, n), {0}};
  for (int k = 0; k < av_graph_edge_count(g); k++) {  // untraced: is there anything past a node?
    AvEdge edge = av_graph_edge(g, k);
    av_push(&d.beyond[edge.u], edge.v);
    if (!av_graph_directed(g)) {
      av_push(&d.beyond[edge.v], edge.u);
    }
  }
  return d;
}

// Depth-first search from u that goes at most `budget` more edges and never revisits its own path.
// Returns whether it reached the target. Sets cut_off if it stopped at a node with more beyond it.
static bool search(Deepening *d, int u, int budget) {
  AvGraph *g = d->g;
  av_enter_with(d->t, "search", {"node", av_str(av_graph_label(g, u))}, {"budget", av_int(budget)});
  ++d->visits[u];
  ++d->total;
  av_graph_set_value(g, u, d->visits[u]);
  if (u == d->target) {
    av_push(&d->path, u);
    av_exit(d->t);
    return true;
  }
  av_push(&d->touched, u);
  if (budget == 0) {
    bool more = false;
    for (int k = 0; k < d->beyond[u].len && !more; k++) {
      more = !d->on_path[d->beyond[u].items[k]];
    }
    if (more) {
      d->cut_off = true;  // the limit stopped us here: a deeper round may find more
      av_graph_mark_node(g, u, "frontier");
    } else {
      av_graph_mark_node(g, u, "visited");
    }
    av_exit(d->t);
    return false;
  }

  av_graph_mark_node(g, u, "active");
  d->on_path[u] = true;
  for (int k = 0; k < av_graph_degree(g, u); k++) {
    int v = av_graph_neighbor(g, u, k);
    if (!d->on_path[v]) {
      av_graph_mark_edge(g, u, v, "tree");
      if (search(d, v, budget - 1)) {
        av_push(&d->path, u);
        av_exit(d->t);
        return true;
      }
      av_graph_mark_edge(g, u, v, "idle");
    }
  }
  d->on_path[u] = false;
  av_graph_mark_node(g, u, "visited");
  av_exit(d->t);
  return false;
}

// Forget this round's marks before the next round starts again from the source.
static void clear(Deepening *d) {
  for (int k = 0; k < d->touched.len; k++) {
    av_graph_mark_node(d->g, d->touched.items[k], "idle");
  }
  d->touched.len = 0;
}

// Return a fewest-edges path from source to target (empty if there is none); set *visited to the number of
// nodes visited.
static AvInts iterative_deepening(AvGraph *g, AvTracer *t, int source, int target, int *visited) {
  Deepening d = make_deepening(g, t, target);
  av_graph_mark_node(g, target, "target");
  int limit = 0;
  while (true) {
    av_set(t, "limit", av_int(limit));
    int before = d.total;
    d.cut_off = false;
    bool found = search(&d, source, limit);
    av_set(t, "visited this round", av_int(d.total - before));
    av_set(t, "visited in all", av_int(d.total));
    *visited = d.total;
    if (found) {
      AvInts path = {0};
      for (int k = d.path.len - 1; k >= 0; k--) av_push(&path, d.path.items[k]);
      for (int k = 0; k < path.len; ++k) {
        av_graph_mark_node(g, path.items[k], "path");
        if (k > 0) {
          av_graph_mark_edge(g, path.items[k - 1], path.items[k], "path");
        }
      }
      return path;
    }
    if (!d.cut_off) {
      av_note(t, "Nothing was cut off by the limit, so every reachable node has been seen: there is no route");
      return (AvInts){0};
    }
    clear(&d);
    ++limit;
  }
}

static void run(const AvJson *input, AvTracer *t) {
  AvGraph *g = av_graph(t, "g", av_get(input, "graph"), NULL);
  int visited;
  iterative_deepening(g, t, (int)av_get_int(input, "source"), (int)av_get_int(input, "target"), &visited);
}

ALGOVIZ_TOPIC("graphs/iterative-deepening-dfs", run);
