// Heavy-light decomposition: cut a tree into chains so that any path crosses only O(log n) of them, and lay each chain out as one stretch of an array.
#include "algoviz/topic.h"

enum { NONE = -1 };

// Path sums on a rooted tree whose nodes carry values.
//
// Every node's heavy child is the child with the largest subtree; the edge to it is heavy and
// the edges to its other children are light. Heavy edges join into chains. The chains are laid
// out one after another in `base`, each from its top node down, so every chain, and every
// stretch of one, is a contiguous range. Going down a light edge at least halves the subtree,
// so a path from any node to the root crosses at most log2(n) light edges.
typedef struct {
  AvTracer *t;
  AvGraph *tree;
  AvArray *values;
  int n;
  int *parent;
  int *depth;
  int *size;
  int *heavy;
  AvInts *children;
  int *head;     // the top node of each node's chain
  int *pos;      // each node's position in base
  int *node_at;  // the node at each position of base
  AvArray *base;
  AvArray *prefix;
  int next_pos;
  AvInts marked;  // nodes the last query marked
} HeavyLight;

static void mark(HeavyLight *hl, int node, const char *state) {
  av_graph_mark_node(hl->tree, node, state);
  if (!av_ints_contains(&hl->marked, node)) {
    av_push(&hl->marked, node);
  }
}

// The size of u's subtree, and its heavy child: the child with the largest subtree (the first, on a tie).
static void sizes(HeavyLight *hl, int u) {
  hl->size[u] = 1;
  for (int k = 0; k < av_graph_degree(hl->tree, u); k++) {
    int v = av_graph_neighbor(hl->tree, u, k);
    if (v == hl->parent[u]) continue;
    hl->parent[v] = u;
    hl->depth[v] = hl->depth[u] + 1;
    av_push(&hl->children[u], v);
    sizes(hl, v);
    hl->size[u] += hl->size[v];
    if (hl->heavy[u] == NONE || hl->size[v] > hl->size[hl->heavy[u]]) {
      hl->heavy[u] = v;
    }
  }
  av_graph_set_value(hl->tree, u, hl->size[u]);
}

// Give u the next position, continue its chain down the heavy edge, then start a new chain at each light child.
static void decompose(HeavyLight *hl, int u, int head) {
  hl->head[u] = head;
  hl->pos[u] = hl->next_pos;
  hl->node_at[hl->next_pos] = u;
  ++hl->next_pos;
  av_graph_set_value(hl->tree, u, hl->pos[u]);
  int value = av_array_get(hl->values, u);
  av_array_set(hl->base, hl->pos[u], value);
  if (hl->heavy[u] != NONE) {
    av_graph_mark_edge(hl->tree, u, hl->heavy[u], "tree");
    decompose(hl, hl->heavy[u], head);
  }
  for (int k = 0; k < hl->children[u].len; k++) {
    int v = hl->children[u].items[k];
    if (v != hl->heavy[u]) {
      av_graph_mark_node(hl->tree, v, "pivot");  // a light child starts a chain of its own
      decompose(hl, v, v);
    }
  }
}

// prefix[i] is the sum of base[0..i-1], so any stretch of base sums with two reads.
static void prefix_sums(HeavyLight *hl) {
  av_note(hl->t, "Prefix sums over base: the sum of base[l..r] is prefix[r + 1] - prefix[l]");
  int running = 0;
  for (int i = 0; i < hl->n; ++i) {
    running += av_array_get(hl->base, i);
    av_array_set(hl->prefix, i + 1, running);
  }
}

static HeavyLight heavy_light_new(AvTracer *t, AvGraph *tree, int root, AvArray *values) {
  int n = av_graph_size(tree);
  HeavyLight hl = {t, tree, values, n, AV_NEW(int, n), AV_NEW(int, n), AV_NEW(int, n), AV_NEW(int, n),
                   AV_NEW(AvInts, n), AV_NEW(int, n), AV_NEW(int, n), AV_NEW(int, n), NULL, NULL, 0, {0}};
  for (int v = 0; v < n; v++) {
    hl.parent[v] = NONE;
    hl.heavy[v] = NONE;
  }
  hl.base = av_array(t, "base", AV_NEW(int, n), n);
  hl.prefix = av_array(t, "prefix", AV_NEW(int, n + 1), n + 1);
  av_legend(t, "tree", "Heavy edge");
  av_legend(t, "pivot", "Chain head");
  av_note(t, "Depth-first: the size of every subtree (beside each node), and each node's heavy child");
  sizes(&hl, root);
  av_note(t, "Lay out the chains: follow heavy edges first, so a chain fills consecutive positions (now beside each node)");
  av_graph_mark_node(tree, root, "pivot");
  decompose(&hl, root, root);
  prefix_sums(&hl);
  return hl;
}

// The sum of base[lo..hi], a stretch of one chain, from two prefix sums.
static int segment(HeavyLight *hl, int lo, int hi) {
  av_array_range(hl->base, "segment", lo, hi);
  for (int i = lo; i <= hi; ++i) {
    mark(hl, hl->node_at[i], "path");
  }
  int upper = av_array_get(hl->prefix, hi + 1);
  int lower = av_array_get(hl->prefix, lo);
  return upper - lower;
}

// The sum of the values on the path from u to v: one chain segment at a time.
static int path_sum(HeavyLight *hl, int u, int v) {
  for (int k = 0; k < hl->marked.len; k++) {
    int node = hl->marked.items[k];
    av_graph_mark_node(hl->tree, node, hl->head[node] == node ? "pivot" : "idle");
  }
  hl->marked.len = 0;
  av_notef(hl->t, "Path from %s to %s", av_graph_label(hl->tree, u), av_graph_label(hl->tree, v));
  mark(hl, u, "target");
  mark(hl, v, "target");
  int total = 0;
  int segments = 0;
  while (hl->head[u] != hl->head[v]) {
    // The node whose chain head is deeper climbs: its whole stretch up to that head is on the path.
    if (hl->depth[hl->head[u]] < hl->depth[hl->head[v]]) {
      int swap = u;
      u = v;
      v = swap;
    }
    int top = hl->head[u];
    total += segment(hl, hl->pos[top], hl->pos[u]);
    ++segments;
    av_set(hl->t, "segments", av_int(segments));
    u = hl->parent[top];  // cross the light edge above the chain
  }
  if (hl->depth[u] > hl->depth[v]) {
    int swap = u;
    u = v;
    v = swap;
  }
  av_note(hl->t, "Both ends are on one chain now: one last stretch");
  total += segment(hl, hl->pos[u], hl->pos[v]);
  ++segments;
  av_set(hl->t, "segments", av_int(segments));
  av_set(hl->t, "sum", av_int(total));
  av_array_range(hl->base, "segment", 0, -1);
  return total;
}

static void run(const AvJson *input, AvTracer *t) {
  AvGraph *tree = av_graph(t, "tree", av_get(input, "tree"), NULL);
  AvArray *values = av_array_json(t, "values", av_get(input, "values"));
  HeavyLight decomposition = heavy_light_new(t, tree, (int)av_get_int(input, "root"), values);
  const AvJson *queries = av_get(input, "queries");
  for (int q = 0; q < av_len(queries); q++) {
    path_sum(&decomposition, (int)av_at_int(av_at(queries, q), 0), (int)av_at_int(av_at(queries, q), 1));
  }
}

ALGOVIZ_TOPIC("trees/heavy-light-decomposition", run);
