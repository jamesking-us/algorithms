// Edmonds' blossom algorithm: a largest matching in any graph, shrinking odd cycles so that augmenting paths can be found.
#include "algoviz/topic.h"

// An undirected graph and a matching in it, grown one augmenting path at a time.
//
// A search from a free root builds a tree of alternating paths. Even nodes are an even number of
// steps from the root (the root itself, and nodes reached along a matched edge); odd nodes are
// reached along an unmatched edge. An edge between two even nodes closes an odd cycle, a blossom:
// every node on it can be reached with an even number of steps one way round or the other, so the
// whole cycle is treated as one even node, its base. `base[v]` is the base of the outermost blossom
// holding v, and `parent` remembers how to walk round it when the path is finally flipped.
typedef struct {
  AvGraph *g;
  AvTracer *t;
  int *match;   // each node's partner, or -1 if it is free
  int *parent;  // an odd node's predecessor on the alternating path back to the root
  int *base;
  bool *even;
  bool *in_blossom;
  int root;
  AvQueue *queue;
  const char **node_shown;
  const char ***edge_shown;
} Blossom;

static Blossom new_blossom(AvGraph *g, AvTracer *t) {
  const int n = av_graph_size(g);
  Blossom b = {0};
  b.g = g;
  b.t = t;
  b.match = AV_NEW(int, n);
  b.parent = AV_NEW(int, n);
  b.base = AV_NEW(int, n);
  b.even = AV_NEW(bool, n);
  b.in_blossom = AV_NEW(bool, n);
  b.root = -1;
  b.queue = av_queue(t, "queue", "g");
  b.node_shown = AV_NEW(const char *, n);
  b.edge_shown = AV_NEW(const char **, n);
  for (int v = 0; v < n; ++v) {
    b.match[v] = -1;
    b.parent[v] = -1;
    b.base[v] = v;
    b.node_shown[v] = "idle";
    b.edge_shown[v] = AV_NEW(const char *, n);
    for (int w = 0; w < n; w++) b.edge_shown[v][w] = "idle";
  }
  return b;
}

// -- what the picture shows ---------------------------------------------------------------

// Mark node v by its role in the search, if that changed.
static void paint(Blossom *b, int v) {
  const char *state;
  if (v == b->root) {
    state = "pivot";
  } else if (b->in_blossom[v]) {
    state = "target";
  } else if (b->even[v]) {
    state = "frontier";
  } else if (b->parent[v] != -1) {
    state = "visited";
  } else if (b->match[v] != -1) {
    state = "path";
  } else {
    state = "idle";
  }
  if (strcmp(b->node_shown[v], state) != 0) {
    b->node_shown[v] = state;
    av_graph_mark_node(b->g, v, state);
  }
}

static void paint_edge(Blossom *b, int u, int v, const char *state) {
  if (strcmp(b->edge_shown[u][v], state) != 0) {
    b->edge_shown[u][v] = state;
    b->edge_shown[v][u] = state;
    av_graph_mark_edge(b->g, u, v, state);
  }
}

static const char *names(const Blossom *b, const AvInts *nodes) {
  const char *text = "";
  for (int i = 0; i < nodes->len; ++i) {
    text = av_format("%s%s%s", text, i > 0 ? " " : "", av_graph_label(b->g, nodes->items[i]));
  }
  return text;
}

// -- the search ---------------------------------------------------------------------------

// The base where the tree paths from two even nodes back to the root first meet.
static int common_base(const Blossom *b, int x, int y) {
  bool *seen = AV_NEW(bool, av_graph_size(b->g));
  while (true) {
    x = b->base[x];
    seen[x] = true;
    if (b->match[x] == -1) {
      break;  // x is the root
    }
    x = b->parent[b->match[x]];
  }
  while (true) {
    y = b->base[y];
    if (seen[y]) {
      return y;
    }
    y = b->parent[b->match[y]];
  }
}

// Walk from even node v up to the base `top`, flagging the blossoms passed.
//
// Each odd node on the way gets `child` as its new parent, so that later a path can leave it
// in the other direction round the cycle.
static void mark_cycle(Blossom *b, int v, int top, int child, bool *cycle) {
  while (b->base[v] != top) {
    cycle[b->base[v]] = true;
    cycle[b->base[b->match[v]]] = true;
    b->parent[v] = child;
    child = b->match[v];
    v = b->parent[b->match[v]];
  }
}

// Edge v-w joins two even nodes: shrink the odd cycle it closes into one blossom.
static void shrink(Blossom *b, int v, int w) {
  const int n = av_graph_size(b->g);
  int top = common_base(b, v, w);
  bool *cycle = AV_NEW(bool, n);
  mark_cycle(b, v, top, w, cycle);
  mark_cycle(b, w, top, v, cycle);
  paint_edge(b, v, w, "target");
  for (int i = 0; i < n; ++i) {
    if (cycle[b->base[i]]) {
      b->base[i] = top;
      if (!b->even[i]) {
        b->even[i] = true;  // an odd node of the blossom can now be left by an unmatched edge
        av_queue_push(b->queue, i);
      }
    }
  }
  AvInts members = {0};
  for (int i = 0; i < n; ++i) {
    if (b->base[i] == top) {
      av_push(&members, i);
    }
  }
  for (int k = 0; k < members.len; k++) {
    b->in_blossom[members.items[k]] = true;
    paint(b, members.items[k]);
  }
  av_notef(b->t, "Odd cycle: blossom %s shrinks into its base %s, an even node", names(b, &members),
           av_graph_label(b->g, top));
}

// Search from a free root. Returns the free node an augmenting path reaches, or -1.
static int find_path(Blossom *b, int root) {
  AvGraph *g = b->g;
  b->root = root;
  b->even[root] = true;
  paint(b, root);
  av_queue_push(b->queue, root);
  while (!av_queue_empty(b->queue)) {
    int v = av_queue_pop(b->queue);
    av_graph_mark_node(g, v, "active");
    b->node_shown[v] = "active";
    for (int k = 0; k < av_graph_degree(g, v); k++) {
      int w = av_graph_neighbor(g, v, k);
      if (b->base[v] == b->base[w] || b->match[v] == w) {
        continue;  // inside one blossom, or the matched edge already in the tree
      }
      if (w == root || (b->match[w] != -1 && b->parent[b->match[w]] != -1)) {
        shrink(b, v, w);  // w is even too
      } else if (b->parent[w] == -1) {
        b->parent[w] = v;
        paint_edge(b, v, w, "tree");
        paint(b, w);
        if (b->match[w] == -1) {
          while (!av_queue_empty(b->queue)) {
            av_queue_pop(b->queue);
          }
          return w;
        }
        int partner = b->match[w];
        b->even[partner] = true;
        paint(b, partner);
        av_queue_push(b->queue, partner);
      }
    }
    paint(b, v);
  }
  return -1;
}

// Flip every edge on the path from the root to the free node `end`.
static void augment(Blossom *b, int end) {
  AvInts path = {0};
  for (int v = end; v != -1; v = b->match[b->parent[v]]) {
    av_push(&path, v);
    av_push(&path, b->parent[v]);
  }
  av_notef(b->t, "Augmenting path %s: every edge on it changes sides", names(b, &path));
  int v = end;
  while (v != -1) {
    int previous = b->parent[v];
    int after = b->match[previous];
    if (after != -1) {
      paint_edge(b, previous, after, "idle");
    }
    b->match[v] = previous;
    b->match[previous] = v;
    paint_edge(b, v, previous, "path");
    v = after;
  }
}

// Forget the search: only the matching stays on screen.
static void reset(Blossom *b) {
  const int n = av_graph_size(b->g);
  b->root = -1;
  for (int v = 0; v < n; ++v) {
    b->parent[v] = -1;
    b->base[v] = v;
    b->even[v] = false;
    b->in_blossom[v] = false;
  }
  for (int v = 0; v < n; ++v) {
    paint(b, v);
  }
  for (int k = 0; k < av_graph_edge_count(b->g); k++) {
    AvEdge e = av_graph_edge(b->g, k);
    paint_edge(b, e.u, e.v, b->match[e.u] == e.v ? "path" : "idle");
  }
}

// Start from the given matched pairs and search from every free node. Returns the number of pairs.
static int grow(Blossom *b, const AvJson *start) {
  for (int i = 0; i < av_len(start); i++) {
    const AvJson *pair = av_at(start, i);
    int x = (int)av_at_int(pair, 0);
    int y = (int)av_at_int(pair, 1);
    b->match[x] = y;
    b->match[y] = x;
    paint_edge(b, x, y, "path");
  }
  for (int v = 0; v < av_graph_size(b->g); ++v) {
    paint(b, v);
  }
  int pairs = av_len(start);
  av_set(b->t, "pairs", av_int(pairs));
  for (int root = 0; root < av_graph_size(b->g); ++root) {
    if (b->match[root] == -1) {
      int end = find_path(b, root);
      if (end != -1) {
        augment(b, end);
        pairs += 1;
        av_set(b->t, "pairs", av_int(pairs));
      } else {
        av_notef(b->t, "No augmenting path starts at %s: it stays free", av_graph_label(b->g, root));
      }
      reset(b);
    }
  }
  return pairs;
}

// Return each node's partner in a largest matching (-1 if it has none), starting from the pairs given.
static int *maximum_matching(AvGraph *g, AvTracer *t, const AvJson *start) {
  Blossom blossom = new_blossom(g, t);
  grow(&blossom, start);
  return blossom.match;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "pivot", "Root");
  av_legend(t, "frontier", "Even");
  av_legend(t, "visited", "Odd");
  av_legend(t, "target", "Blossom");
  av_legend(t, "path", "Matched");
  AvGraph *g = av_graph(t, "g", av_get(input, "graph"), NULL);
  maximum_matching(g, t, av_get(input, "matching"));
}

ALGOVIZ_TOPIC("graphs/edmonds-blossom", run);
