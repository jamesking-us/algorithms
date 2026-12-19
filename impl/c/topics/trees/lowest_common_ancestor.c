// Lowest common ancestor by binary lifting: a table of every node's 1st, 2nd, 4th, 8th... ancestor lets two nodes climb to where their paths meet in O(log n) jumps.
#include "algoviz/topic.h"

// The number of rows: jumps of 1, 2, ..., 2^(levels - 1) add up to at least n - 1, the deepest depth.
static int levels_for(int n) {
  int levels = 1;
  while ((1 << levels) < n) {
    ++levels;
  }
  return levels;
}

static const char **row_labels(int levels) {
  const char **rows = AV_NEW(const char *, levels);
  for (int k = 0; k < levels; ++k) {
    rows[k] = av_format("%d up", 1 << k);
  }
  return rows;
}

static const char **node_labels(const AvGraph *tree) {
  const char **labels = AV_NEW(const char *, av_graph_size(tree));
  for (int v = 0; v < av_graph_size(tree); ++v) {
    labels[v] = av_graph_label(tree, v);
  }
  return labels;
}

// Answers lowest-common-ancestor queries on a rooted tree.
//
// up[k][v] is the ancestor 2^k levels above v. The root counts as its own parent, so a
// jump past the top stops at the root. Each row follows from the row above:
// up[k][v] = up[k - 1][up[k - 1][v]], two jumps of half the length.
typedef struct {
  AvTracer *t;
  AvGraph *tree;
  int n;
  int levels;
  AvGrid *up;
  int *depth;
  AvInts marked;  // nodes the last query marked
} BinaryLifting;

static int depth(const BinaryLifting *bl, int v) { return bl->depth[v]; }

static void mark(BinaryLifting *bl, int node, const char *state) {
  av_graph_mark_node(bl->tree, node, state);
  if (!av_ints_contains(&bl->marked, node)) {
    av_push(&bl->marked, node);
  }
}

// Show a climber leaving one node for another.
static void climb(BinaryLifting *bl, int old_node, int new_node) {
  mark(bl, old_node, "visited");
  mark(bl, new_node, "active");
}

// Breadth-first from the root: every node's depth (beside it) and parent (row 1 up).
static void parents(BinaryLifting *bl, int root) {
  av_note(bl->t, "Breadth-first from the root: the depth of each node, and its parent in row 1 up");
  AvQueue *queue = av_queue(bl->t, "queue", "tree");
  bool *seen = AV_NEW(bool, bl->n);
  seen[root] = true;
  av_graph_set_value(bl->tree, root, 0);
  av_grid_set(bl->up, 0, root, root);  // the root is its own parent
  av_queue_push(queue, root);
  while (!av_queue_empty(queue)) {
    int u = av_queue_pop(queue);
    for (int k = 0; k < av_graph_degree(bl->tree, u); k++) {
      int v = av_graph_neighbor(bl->tree, u, k);
      if (!seen[v]) {
        seen[v] = true;
        bl->depth[v] = depth(bl, u) + 1;
        av_graph_set_value(bl->tree, v, depth(bl, v));
        av_grid_set(bl->up, 0, v, u);
        av_queue_push(queue, v);
      }
    }
  }
}

// Row k from row k - 1: going up 2^k is going up 2^(k-1) twice.
static void fill(BinaryLifting *bl) {
  for (int k = 1; k < bl->levels; ++k) {
    av_notef(bl->t, "Row %d up: %d up, then %d up again from there", 1 << k, 1 << (k - 1), 1 << (k - 1));
    for (int v = 0; v < bl->n; ++v) {
      int halfway = av_grid_get(bl->up, k - 1, v);
      int above = av_grid_get(bl->up, k - 1, halfway);
      av_grid_set(bl->up, k, v, above);
    }
  }
}

static BinaryLifting binary_lifting_new(AvTracer *t, AvGraph *tree, int root) {
  BinaryLifting bl = {t, tree, av_graph_size(tree), 0, NULL, NULL, {0}};
  bl.levels = levels_for(bl.n);
  bl.up = av_table(t, "up", row_labels(bl.levels), bl.levels, node_labels(tree), bl.n);
  bl.depth = AV_NEW(int, bl.n);
  parents(&bl, root);
  fill(&bl);
  return bl;
}

// The deepest node that is an ancestor of both a and b (a node counts as its own ancestor).
static int lca(BinaryLifting *bl, int a, int b) {
  for (int k = 0; k < bl->marked.len; k++) {
    av_graph_mark_node(bl->tree, bl->marked.items[k], "idle");
  }
  bl->marked.len = 0;
  av_notef(bl->t, "Lowest common ancestor of %s and %s", av_graph_label(bl->tree, a), av_graph_label(bl->tree, b));
  mark(bl, a, "active");
  mark(bl, b, "active");
  if (depth(bl, a) < depth(bl, b)) {
    int swap = a;  // let a be the deeper one
    a = b;
    b = swap;
  }
  int diff = depth(bl, a) - depth(bl, b);
  if (diff > 0) {
    av_notef(bl->t, "%s is %d levels deeper: lift it by the powers of two that add up to %d", av_graph_label(bl->tree, a),
             diff, diff);
  }
  for (int k = 0; k < bl->levels; ++k) {
    if ((diff >> k) & 1) {
      int above = av_grid_get(bl->up, k, a);
      climb(bl, a, above);
      a = above;
    }
  }
  if (a == b) {
    av_note(bl->t, "They meet: one node was an ancestor of the other");
  } else {
    av_note(bl->t, "Same depth, different nodes: lift both by each power of two, largest first, unless they would meet");
    for (int k = bl->levels - 1; k >= 0; --k) {
      int above_a = av_grid_get(bl->up, k, a);
      int above_b = av_grid_get(bl->up, k, b);
      if (above_a != above_b) {  // still below the meeting point: take the jump
        climb(bl, a, above_a);
        climb(bl, b, above_b);
        a = above_a;
        b = above_b;
      }
    }
    int parent = av_grid_get(bl->up, 0, a);  // a and b are now children of the answer
    mark(bl, a, "visited");
    mark(bl, b, "visited");
    a = parent;
  }
  mark(bl, a, "path");
  av_set(bl->t, "lca", av_str(av_graph_label(bl->tree, a)));
  return a;
}

static void run(const AvJson *input, AvTracer *t) {
  AvGraph *tree = av_graph(t, "tree", av_get(input, "tree"), NULL);
  BinaryLifting lifting = binary_lifting_new(t, tree, (int)av_get_int(input, "root"));
  const AvJson *queries = av_get(input, "queries");
  for (int q = 0; q < av_len(queries); q++) {
    lca(&lifting, (int)av_at_int(av_at(queries, q), 0), (int)av_at_int(av_at(queries, q), 1));
  }
}

ALGOVIZ_TOPIC("trees/lowest-common-ancestor", run);
