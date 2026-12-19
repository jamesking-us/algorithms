// Yen's algorithm: the k cheapest loopless paths from a source to a target, each new one a detour from one found before.
#include "algoviz/topic.h"

#define INFINITE INFINITY

static void reverse_ints(AvInts *v) {
  for (int i = 0, j = v->len - 1; i < j; i++, j--) {
    int swap = v->items[i];
    v->items[i] = v->items[j];
    v->items[j] = swap;
  }
}

// Dijkstra's algorithm on what is left of the graph: the cheapest path from source to target, or an empty list if
// there is none. The next node to settle is the unsettled one with the smallest distance, the lower number on a tie.
static AvInts cheapest_path(AvGraph *g, int source, int target, const bool *removed_node, bool *const *removed_edge) {
  const int n = av_graph_size(g);
  double *dist = AV_NEW(double, n);
  int *parent = AV_NEW(int, n);
  bool *done = AV_NEW(bool, n);
  for (int v = 0; v < n; v++) {
    dist[v] = INFINITE;
    parent[v] = -1;
  }
  dist[source] = 0;
  while (true) {
    int u = -1;
    for (int v = 0; v < n; ++v) {
      if (!done[v] && !removed_node[v] && dist[v] < INFINITE && (u == -1 || dist[v] < dist[u])) {
        u = v;
      }
    }
    if (u == -1 || u == target) {
      break;
    }
    done[u] = true;
    for (int k = 0; k < av_graph_degree(g, u); k++) {
      int v = av_graph_neighbor(g, u, k);
      if (removed_node[v] || removed_edge[u][v]) {
        continue;
      }
      double candidate = dist[u] + av_graph_weight(g, u, v);
      if (candidate < dist[v]) {
        dist[v] = candidate;
        parent[v] = u;
      }
    }
  }
  if (dist[target] == INFINITE) {
    return (AvInts){0};
  }
  AvInts path = {0};
  av_push(&path, target);
  while (av_last(&path) != source) {
    int up = parent[av_last(&path)];
    av_push(&path, up);
  }
  reverse_ints(&path);
  return path;
}

static int path_cost(const AvGraph *g, const AvInts *path) {
  double total = 0;
  for (int i = 0; i + 1 < path->len; ++i) {
    total += av_graph_weight(g, path->items[i], path->items[i + 1]);
  }
  return (int)total;
}

// The path as its node labels, e.g. "C-E-F-H (cost 5)".
static const char *describe(const AvGraph *g, const AvInts *path) {
  const char *text = "";
  for (int i = 0; i < path->len; ++i) {
    text = av_format("%s%s%s", text, i > 0 ? "-" : "", av_graph_label(g, path->items[i]));
  }
  return av_format("%s (cost %d)", text, path_cost(g, path));
}

static bool same_path(const AvInts *a, const AvInts *b) {
  if (a->len != b->len) return false;
  for (int i = 0; i < a->len; i++) {
    if (a->items[i] != b->items[i]) return false;
  }
  return true;
}

typedef AV_VEC(AvInts) Paths;

typedef struct {
  AvGraph *g;
  AvTracer *t;
  Paths found;       // the paths found so far, cheapest first
  Paths candidates;  // every candidate ever offered, in order: its number is its place here
  AvPriorityQueue *queue;
  bool **in_found;  // edges on a path found so far
} Yen;

static bool **bool_matrix(int n) {
  bool **m = AV_NEW(bool *, n);
  for (int u = 0; u < n; u++) m[u] = AV_NEW(bool, n);
  return m;
}

static void accept(Yen *y, const AvInts *path) {
  AvGraph *g = y->g;
  av_push(&y->found, av_ints_copy(path));
  for (int i = 0; i + 1 < path->len; ++i) {
    y->in_found[path->items[i]][path->items[i + 1]] = true;
    if (!av_graph_directed(g)) {
      y->in_found[path->items[i + 1]][path->items[i]] = true;
    }
    av_graph_mark_edge(g, path->items[i], path->items[i + 1], "path");
  }
  av_set(y->t, av_format("path %d", y->found.len), av_str(describe(g, path)));
}

// Put an edge back as it was: part of a path found, or plain.
static void restore(Yen *y, int u, int v) { av_graph_mark_edge(y->g, u, v, y->in_found[u][v] ? "path" : "idle"); }

typedef struct {
  int u;
  int v;
} Pair;

// Leave the previous path at its node i, and find the cheapest way to the target that is not a path found already.
static void spur(Yen *y, const AvInts *previous, int i, int target) {
  AvGraph *g = y->g;
  AvTracer *t = y->t;
  const int n = av_graph_size(g);
  const int *root = previous->items;  // root[0..i]
  int spur_node = previous->items[i];
  bool *removed_node = AV_NEW(bool, n);
  bool **removed_edge = bool_matrix(n);
  // The root path may not be crossed again, and no found path that shares the root may be followed onwards.
  for (int k = 0; k < i; ++k) {
    removed_node[root[k]] = true;
  }
  for (int f = 0; f < y->found.len; f++) {
    const AvInts *path = &y->found.items[f];
    if (path->len > i + 1) {
      bool shares = true;
      for (int k = 0; k <= i; k++) {
        if (path->items[k] != root[k]) shares = false;
      }
      if (shares) {
        removed_edge[path->items[i]][path->items[i + 1]] = true;
      }
    }
  }

  av_graph_mark_node(g, spur_node, "pivot");
  for (int k = 0; k < i; ++k) {
    av_graph_mark_node(g, root[k], "rejected");
    av_graph_mark_edge(g, root[k], root[k + 1], "tree");
  }
  AV_VEC(Pair) removed = {0};
  for (int u = 0; u < n; ++u) {
    for (int v = 0; v < n; ++v) {
      if (removed_edge[u][v]) {
        av_push(&removed, (Pair){u, v});
      }
    }
  }
  for (int r = 0; r < removed.len; r++) {
    av_graph_mark_edge(g, removed.items[r].u, removed.items[r].v, "rejected");
  }

  AvInts detour = cheapest_path(g, spur_node, target, removed_node, removed_edge);
  if (detour.len > 0) {
    for (int k = 0; k + 1 < detour.len; ++k) {
      av_graph_mark_edge(g, detour.items[k], detour.items[k + 1], "frontier");
    }
    AvInts whole = {0};
    for (int k = 0; k < i; k++) av_push(&whole, root[k]);
    for (int k = 0; k < detour.len; k++) av_push(&whole, detour.items[k]);
    bool known = false;
    for (int c = 0; c < y->candidates.len; c++) {
      if (same_path(&y->candidates.items[c], &whole)) known = true;
    }
    if (known) {
      av_notef(t, "Spur from %s gives %s again: it is already a candidate", av_graph_label(g, spur_node),
               describe(g, &whole));
    } else {
      av_push(&y->candidates, whole);
      av_priority_queue_push(y->queue, y->candidates.len, path_cost(g, &whole));
      av_notef(t, "Spur from %s: candidate %d is %s", av_graph_label(g, spur_node), y->candidates.len,
               describe(g, &whole));
    }
    for (int k = 0; k + 1 < detour.len; ++k) {
      restore(y, detour.items[k], detour.items[k + 1]);
    }
  } else {
    av_notef(t, "Spur from %s: with those edges removed the target cannot be reached", av_graph_label(g, spur_node));
  }

  for (int r = 0; r < removed.len; r++) {
    restore(y, removed.items[r].u, removed.items[r].v);
  }
  for (int k = 0; k < i; ++k) {
    av_graph_mark_node(g, root[k], "idle");
    restore(y, root[k], root[k + 1]);
  }
  av_graph_mark_node(g, spur_node, "idle");
}

// Return up to k loopless paths from source to target, cheapest first.
static Paths yen(AvGraph *g, AvTracer *t, int source, int target, int k) {
  const int n = av_graph_size(g);
  Yen search = {g, t, {0}, {0}, av_priority_queue(t, "candidates", NULL), bool_matrix(n)};
  av_graph_mark_node(g, target, "target");
  bool *nothing_removed = AV_NEW(bool, n);
  bool **no_edge_removed = bool_matrix(n);
  AvInts first = cheapest_path(g, source, target, nothing_removed, no_edge_removed);
  if (first.len == 0) {
    av_note(t, "The target cannot be reached at all");
    return (Paths){0};
  }
  accept(&search, &first);
  while (search.found.len < k) {
    AvInts previous = av_ints_copy(&av_last(&search.found));
    for (int i = 0; i + 1 < previous.len; ++i) {
      spur(&search, &previous, i, target);
    }
    if (av_priority_queue_empty(search.queue)) {
      av_notef(t, "No candidates are left: there are only %d loopless paths", search.found.len);
      break;
    }
    int best = av_priority_queue_pop(search.queue);
    AvInts chosen = search.candidates.items[best - 1];
    accept(&search, &chosen);
  }
  return search.found;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "pivot", "Spur node");
  av_legend(t, "tree", "Root path");
  av_legend(t, "rejected", "Removed");
  av_legend(t, "frontier", "Detour");
  av_legend(t, "path", "Path found");
  AvGraph *g = av_graph(t, "g", av_get(input, "graph"), NULL);
  yen(g, t, (int)av_get_int(input, "source"), (int)av_get_int(input, "target"), (int)av_get_int(input, "k"));
}

ALGOVIZ_TOPIC("graphs/yen-k-shortest-paths", run);
