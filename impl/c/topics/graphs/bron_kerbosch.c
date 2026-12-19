// Bron-Kerbosch with pivoting: list every maximal clique of an undirected graph.
#include "algoviz/topic.h"

static int compare_ints(const void *a, const void *b) {
  int x = *(const int *)a;
  int y = *(const int *)b;
  return (x > y) - (x < y);
}

static void sort_ints(AvInts *v) { av_sort(v->items, v->len, sizeof v->items[0], compare_ints); }

// The recursive search. Sets of nodes are vectors in increasing node order.
typedef struct {
  AvGraph *g;
  AvTracer *t;
  AvText *found;
  bool **adjacent;
  const char **shown;  // the mark each node has on screen
  AV_VEC(AvInts) cliques;
} CliqueFinder;

static CliqueFinder new_clique_finder(AvGraph *g, AvTracer *t, AvText *found) {
  const int n = av_graph_size(g);
  CliqueFinder f = {g, t, found, AV_NEW(bool *, n), AV_NEW(const char *, n), {0}};
  for (int u = 0; u < n; u++) {
    f.adjacent[u] = AV_NEW(bool, n);
    f.shown[u] = "idle";
  }
  for (int k = 0; k < av_graph_edge_count(g); k++) {
    AvEdge e = av_graph_edge(g, k);
    f.adjacent[e.u][e.v] = true;
    f.adjacent[e.v][e.u] = true;
  }
  return f;
}

// Colour the nodes of R, P and X and the pivot, changing only the marks that differ.
static void show(CliqueFinder *f, const AvInts *r, const AvInts *p, const AvInts *x, int pivot) {
  for (int v = 0; v < av_graph_size(f->g); ++v) {
    const char *state;
    if (v == pivot) {
      state = "pivot";
    } else if (av_ints_contains(r, v)) {
      state = "path";
    } else if (av_ints_contains(p, v)) {
      state = "frontier";
    } else if (av_ints_contains(x, v)) {
      state = "rejected";
    } else {
      state = "idle";
    }
    if (strcmp(f->shown[v], state) != 0) {
      f->shown[v] = state;
      av_graph_mark_node(f->g, v, state);
    }
  }
}

static const char *names(const CliqueFinder *f, const AvInts *nodes) {
  const char *text = "{";
  for (int i = 0; i < nodes->len; ++i) {
    text = av_format("%s%s%s", text, i > 0 ? ", " : "", av_graph_label(f->g, nodes->items[i]));
  }
  return av_format("%s}", text);
}

// The node of P or X with the most neighbours in P (the first in node order on a tie).
static int choose_pivot(const CliqueFinder *f, const AvInts *p, const AvInts *x) {
  AvInts candidates = av_ints_copy(p);
  for (int i = 0; i < x->len; i++) av_push(&candidates, x->items[i]);
  sort_ints(&candidates);
  int pivot = -1;
  int most = -1;
  for (int i = 0; i < candidates.len; i++) {
    int u = candidates.items[i];
    int count = 0;
    for (int j = 0; j < p->len; j++) {
      if (f->adjacent[u][p->items[j]]) {
        count += 1;
      }
    }
    if (count > most) {
      pivot = u;
      most = count;
    }
  }
  return pivot;
}

// Report every maximal clique that contains all of R, some of P and none of X.
//
// R is a clique; P holds the nodes that could extend it and X those that could too but whose
// cliques have all been reported already.
static void expand(CliqueFinder *f, const AvInts *r, AvInts p, AvInts x) {
  av_enter_with(f->t, "expand", {"R", av_str(names(f, r))}, {"P", av_str(names(f, &p))}, {"X", av_str(names(f, &x))});
  if (p.len == 0 && x.len == 0) {
    show(f, r, &p, &x, -1);
    av_push(&f->cliques, av_ints_copy(r));
    for (int i = 0; i < r->len; i++) {
      av_graph_mark_node(f->g, r->items[i], "done");
      f->shown[r->items[i]] = "done";
    }
    const char *text = "{";
    for (int i = 0; i < r->len; ++i) {
      text = av_format("%s%s%s", text, i > 0 ? "," : "", av_graph_label(f->g, r->items[i]));
    }
    av_text_append(f->found, av_format("%s} ", text));
  } else if (p.len == 0) {
    show(f, r, &p, &x, -1);  // everything that could extend R is in X: these cliques were reported already
  } else {
    int pivot = choose_pivot(f, &p, &x);
    show(f, r, &p, &x, pivot);
    // Every maximal clique contains the pivot or one of its non-neighbours, so branching on those is enough.
    AvInts branches = {0};
    for (int i = 0; i < p.len; i++) {
      if (!f->adjacent[pivot][p.items[i]]) {
        av_push(&branches, p.items[i]);
      }
    }
    for (int b = 0; b < branches.len; b++) {
      int v = branches.items[b];
      AvInts next_r = av_ints_copy(r);
      av_push(&next_r, v);
      sort_ints(&next_r);
      AvInts next_p = {0};
      for (int i = 0; i < p.len; i++) {
        if (f->adjacent[v][p.items[i]]) {
          av_push(&next_p, p.items[i]);
        }
      }
      AvInts next_x = {0};
      for (int i = 0; i < x.len; i++) {
        if (f->adjacent[v][x.items[i]]) {
          av_push(&next_x, x.items[i]);
        }
      }
      expand(f, &next_r, next_p, next_x);
      av_remove(&p, av_ints_index(&p, v));
      av_push(&x, v);
      sort_ints(&x);
      show(f, r, &p, &x, pivot);
    }
  }
  av_exit(f->t);
}

// Return every maximal clique, each as a list of nodes in increasing order, in the order they are found.
static void maximal_cliques(AvGraph *g, AvTracer *t) {
  AvText *found = av_text(t, "cliques", "");
  CliqueFinder finder = new_clique_finder(g, t, found);
  AvInts all = {0};
  for (int v = 0; v < av_graph_size(g); ++v) {
    av_push(&all, v);
  }
  AvInts none = {0};
  expand(&finder, &none, all, (AvInts){0});
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "path", "In R (the clique)");
  av_legend(t, "frontier", "In P (candidates)");
  av_legend(t, "rejected", "In X (excluded)");
  av_legend(t, "done", "Maximal clique");
  AvGraph *g = av_graph(t, "g", av_get(input, "graph"), NULL);
  maximal_cliques(g, t);
}

ALGOVIZ_TOPIC("graphs/bron-kerbosch", run);
