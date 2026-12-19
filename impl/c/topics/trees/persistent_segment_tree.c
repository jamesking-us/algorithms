// A persistent segment tree: each point update makes a new version by copying one path of nodes, and every old version can still be queried.
#include "algoviz/topic.h"

typedef AV_VEC(AvNode *) NodeList;

// Range sums over every version of an array of integers.
//
// A node stands for a stretch values[lo..hi] and holds its sum. Nodes are never changed
// once they are finished. An update copies the nodes on the path from a version's root
// down to the changed leaf, about log n of them; each copy links to one new child and
// to one old child that the two versions share. A version is nothing but its root.
typedef struct {
  AvTracer *t;
  int n;
  AvArray *values;
  AvNodes *nodes;
  NodeList roots;   // the root of each version
  NodeList marked;  // nodes the last operation marked
} PersistentSegmentTree;

// Show which of the positions a tree node stands for.
static void show_span(PersistentSegmentTree *tree, int node_lo, int node_hi) {
  av_array_range(tree->values, "node", node_lo, node_hi);
}

static void mark(PersistentSegmentTree *tree, AvNode *node, const char *state) {
  av_node_mark(node, state);
  av_push(&tree->marked, node);
}

static void clear_marks(PersistentSegmentTree *tree) {
  for (int k = 0; k < tree->marked.len; k++) {
    av_node_mark(tree->marked.items[k], "idle");
  }
  tree->marked.len = 0;
}

static void add_version(PersistentSegmentTree *tree, AvNode *root) {
  av_nodes_pointer(tree->nodes, av_format("v%d", tree->roots.len), root);
  av_push(&tree->roots, root);
}

// The subtree for values[lo..hi].
static AvNode *build(PersistentSegmentTree *tree, int lo, int hi) {
  if (lo == hi) {
    int value = av_array_get(tree->values, lo);
    return av_nodes_create(tree->nodes, value);
  }
  AvNode *node = av_nodes_create(tree->nodes, 0);
  int mid = (lo + hi) / 2;
  AvNode *left = build(tree, lo, mid);
  av_node_set_left(node, left);
  AvNode *right = build(tree, mid + 1, hi);
  av_node_set_right(node, right);
  int left_sum = av_node_value(left);
  int right_sum = av_node_value(right);
  av_node_set_value(node, left_sum + right_sum);
  return node;
}

// A copy of the old subtree for values[lo..hi] with values[index] changed. Only the path is copied.
static AvNode *update_path(PersistentSegmentTree *tree, AvNode *old, int lo, int hi, int index, int value) {
  show_span(tree, lo, hi);
  if (lo == hi) {
    AvNode *leaf = av_nodes_create(tree->nodes, value);
    mark(tree, leaf, "frontier");
    return leaf;
  }
  int old_sum = av_node_value(old);
  AvNode *copy = av_nodes_create(tree->nodes, old_sum);  // the same sum for now, and soon the same children but one
  mark(tree, copy, "frontier");
  int mid = (lo + hi) / 2;
  if (index <= mid) {
    AvNode *shared = av_node_right(old);
    av_node_set_right(copy, shared);
    mark(tree, shared, "tree");
    AvNode *changed = update_path(tree, av_node_left(old), lo, mid, index, value);
    av_node_set_left(copy, changed);
  } else {
    AvNode *shared = av_node_left(old);
    av_node_set_left(copy, shared);
    mark(tree, shared, "tree");
    AvNode *changed = update_path(tree, av_node_right(old), mid + 1, hi, index, value);
    av_node_set_right(copy, changed);
  }
  show_span(tree, lo, hi);
  int left_sum = av_node_value(av_node_left(copy));
  int right_sum = av_node_value(av_node_right(copy));
  av_node_set_value(copy, left_sum + right_sum);
  return copy;
}

static int sum(PersistentSegmentTree *tree, AvNode *node, int node_lo, int node_hi, int lo, int hi) {
  show_span(tree, node_lo, node_hi);
  if (hi < node_lo || node_hi < lo) {
    mark(tree, node, "rejected");  // no overlap
    return 0;
  }
  if (lo <= node_lo && node_hi <= hi) {
    mark(tree, node, "path");  // entirely inside: its sum is used whole
    return av_node_value(node);
  }
  mark(tree, node, "active");
  int mid = (node_lo + node_hi) / 2;
  int left = sum(tree, av_node_left(node), node_lo, mid, lo, hi);
  int right = sum(tree, av_node_right(node), mid + 1, node_hi, lo, hi);
  return left + right;
}

// A new version: `version` with values[index] set to `value`. Returns its number.
static int update(PersistentSegmentTree *tree, int version, int index, int value) {
  clear_marks(tree);
  av_array_range(tree->values, "query", 0, -1);
  av_notef(tree->t, "Version %d: version %d with position %d set to %d", tree->roots.len, version, index, value);
  AvNode *root = update_path(tree, tree->roots.items[version], 0, tree->n - 1, index, value);
  add_version(tree, root);
  return tree->roots.len - 1;
}

// The sum of values[lo..hi] in the given version, both ends included.
static int range_sum(PersistentSegmentTree *tree, int version, int lo, int hi) {
  clear_marks(tree);
  av_array_range(tree->values, "query", lo, hi);
  av_notef(tree->t, "Sum positions %d to %d in version %d, starting from its root", lo, hi, version);
  int total = sum(tree, tree->roots.items[version], 0, tree->n - 1, lo, hi);
  av_set(tree->t, "sum", av_int(total));
  return total;
}

static void run(const AvJson *input, AvTracer *t) {
  const AvJson *values = av_get(input, "values");
  PersistentSegmentTree tree = {t, av_len(values), NULL, NULL, {0}, {0}};
  tree.values = av_array_json(t, "values", values);
  tree.nodes = av_nodes(t, "tree", "tree");
  av_legend(t, "frontier", "New copy");
  av_legend(t, "tree", "Shared");
  av_note(t, "Build version 0: each node gets the sum of its stretch, from its two children");
  add_version(&tree, build(&tree, 0, tree.n - 1));
  av_note(t, "The values show version 0. A new version writes nothing here: only new nodes");
  const AvJson *operations = av_get(input, "operations");
  for (int k = 0; k < av_len(operations); k++) {
    const AvJson *operation = av_at(operations, k);
    const char *name = av_at_str(operation, 0);
    int a = (int)av_at_int(operation, 1);
    int b = (int)av_at_int(operation, 2);
    int c = (int)av_at_int(operation, 3);
    if (strcmp(name, "update") == 0) {
      update(&tree, a, b, c);
    } else if (strcmp(name, "sum") == 0) {
      range_sum(&tree, a, b, c);
    }
  }
}

ALGOVIZ_TOPIC("trees/persistent-segment-tree", run);
