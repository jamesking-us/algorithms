// A segment tree: the sums of a hierarchy of ranges, so that any range can be summed, or a value changed, in O(log n).
#include "algoviz/topic.h"

// Range sums over an array of integers, with point updates.
//
// The tree is stored in an array: the root is tree[0] and the children of tree[i] are
// tree[2i+1] and tree[2i+2]. The last `leaves` cells are the leaves, and leaf k is values[k].
typedef struct {
  AvTracer *t;
  int n;
  int leaves;
  AvArray *tree;
  AvArray *values;
  AvInts marked;  // tree nodes the last operation marked
  bool query_shown;
} SegmentTree;

// The smallest power of two that is at least n, so that all the leaves are on the bottom level.
static int leaves_for(int n) {
  int leaves = 1;
  while (leaves < n) {
    leaves *= 2;
  }
  return leaves;
}

// Show which of the values a tree node stands for.
static void show_span(SegmentTree *st, int node_lo, int node_hi) {
  av_array_range(st->values, "node", node_lo, node_hi < st->n - 1 ? node_hi : st->n - 1);
}

static void mark(SegmentTree *st, int node, const char *state) {
  av_array_mark(st->tree, node, state);
  av_push(&st->marked, node);
}

// Remove the marks the previous operation left on the tree.
static void clear_marks(SegmentTree *st) {
  for (int k = 0; k < st->marked.len; k++) {
    av_array_mark(st->tree, st->marked.items[k], "idle");
  }
  st->marked.len = 0;
}

// Copy the values into the leaves, then give every parent the sum of its two children.
static void build(SegmentTree *st) {
  av_note(st->t, "Build: copy the values into the leaves");
  int first_leaf = st->leaves - 1;
  for (int k = 0; k < st->n; ++k) {
    av_array_set(st->tree, first_leaf + k, av_array_get(st->values, k));
  }
  av_note(st->t, "Then every parent, from the last one back to the root, gets the sum of its two children");
  for (int node = first_leaf - 1; node >= 0; --node) {
    int left = av_array_get(st->tree, 2 * node + 1);
    int right = av_array_get(st->tree, 2 * node + 2);
    av_array_set(st->tree, node, left + right);
  }
}

static SegmentTree segment_tree_new(AvTracer *t, const int *values, int n) {
  SegmentTree st = {t, n, leaves_for(n), NULL, NULL, {0}, false};
  st.tree = av_heap_array(t, "tree", AV_NEW(int, 2 * st.leaves - 1), 2 * st.leaves - 1);
  st.values = av_array(t, "values", values, n);
  build(&st);
  return st;
}

// The sum of the part of values[lo..hi] that lies under a node. The node stands for values[node_lo..node_hi].
static int sum(SegmentTree *st, int node, int node_lo, int node_hi, int lo, int hi) {
  show_span(st, node_lo, node_hi);
  if (hi < node_lo || node_hi < lo) {
    mark(st, node, "rejected");  // no overlap: nothing under this node is wanted
    return 0;
  }
  if (lo <= node_lo && node_hi <= hi) {
    mark(st, node, "path");  // entirely inside the query: its sum is used whole
    return av_array_get(st->tree, node);
  }
  mark(st, node, "active");  // partly inside: ask both children
  int mid = (node_lo + node_hi) / 2;
  int left = sum(st, 2 * node + 1, node_lo, mid, lo, hi);
  int right = sum(st, 2 * node + 2, mid + 1, node_hi, lo, hi);
  return left + right;
}

// The sum of values[lo..hi], both ends included.
static int range_sum(SegmentTree *st, int lo, int hi) {
  clear_marks(st);
  av_array_range(st->values, "query", lo, hi);
  st->query_shown = true;
  int total = sum(st, 0, 0, st->leaves - 1, lo, hi);
  av_set(st->t, "sum", av_int(total));
  return total;
}

// Set values[index] and repair the sums on the path from its leaf up to the root.
static void update(SegmentTree *st, int index, int value) {
  clear_marks(st);
  if (st->query_shown) {
    av_array_range(st->values, "query", 0, -1);
    st->query_shown = false;
  }
  av_array_set(st->values, index, value);
  int node = st->leaves - 1 + index;
  int width = 1;  // how many values the node stands for
  show_span(st, index, index);
  mark(st, node, "active");
  av_array_set(st->tree, node, value);
  while (node > 0) {
    node = (node - 1) / 2;
    width *= 2;
    int node_lo = index - index % width;
    show_span(st, node_lo, node_lo + width - 1);
    mark(st, node, "active");
    int left = av_array_get(st->tree, 2 * node + 1);
    int right = av_array_get(st->tree, 2 * node + 2);
    av_array_set(st->tree, node, left + right);
  }
}

static void apply(SegmentTree *st, const AvJson *operation) {
  const char *name = av_at_str(operation, 0);
  if (strcmp(name, "range_sum") == 0) {
    range_sum(st, (int)av_at_int(operation, 1), (int)av_at_int(operation, 2));
  } else if (strcmp(name, "update") == 0) {
    update(st, (int)av_at_int(operation, 1), (int)av_at_int(operation, 2));
  }
}

static void run(const AvJson *input, AvTracer *t) {
  const AvJson *values = av_get(input, "values");
  SegmentTree st = segment_tree_new(t, av_as_ints(values), av_len(values));
  const AvJson *operations = av_get(input, "operations");
  for (int k = 0; k < av_len(operations); k++) {
    apply(&st, av_at(operations, k));
  }
}

ALGOVIZ_TOPIC("trees/segment-tree", run);
