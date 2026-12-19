// A segment tree with lazy propagation: add a number to every value in a range, or sum any range, in O(log n).
#include "algoviz/topic.h"

typedef AV_VEC(AvNode *) NodeList;

// Range sums over an array of integers, with range additions.
//
// Each node stands for a stretch values[lo..hi] and holds its sum. A node above the leaves
// may also hold a pending addition, its tag (shown beside it): an amount already added to
// every value of the stretch, and so to the node's sum, but not yet to the sums below it.
// Before anything goes below a tagged node, the tag is pushed down to its two children.
typedef struct {
  AvTracer *t;
  int n;
  AvArray *values;
  AvNodes *nodes;
  AvNode *root;
  AvInts pending;   // the tag of each node, by node id
  NodeList marked;  // nodes the last operation marked
} LazySegmentTree;

// +3 or -2, or nothing for no tag.
static const char *tag_text(int tag) {
  if (tag == 0) {
    return "";
  }
  return tag > 0 ? av_format("+%d", tag) : av_format("%d", tag);
}

static AvNode *create(LazySegmentTree *tree, int value) {
  av_push(&tree->pending, 0);
  return av_nodes_create(tree->nodes, value);
}

// The subtree for values[lo..hi].
static AvNode *build(LazySegmentTree *tree, int lo, int hi) {
  if (lo == hi) {
    int value = av_array_get(tree->values, lo);
    return create(tree, value);
  }
  AvNode *node = create(tree, 0);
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

// Clear the previous operation's marks and show the new range.
static void start(LazySegmentTree *tree, int lo, int hi) {
  for (int k = 0; k < tree->marked.len; k++) {
    av_node_mark(tree->marked.items[k], "idle");
  }
  tree->marked.len = 0;
  av_array_range(tree->values, "query", lo, hi);
}

// Show which of the values a tree node stands for.
static void show_span(LazySegmentTree *tree, int node_lo, int node_hi) {
  av_array_range(tree->values, "node", node_lo, node_hi);
}

static void mark(LazySegmentTree *tree, AvNode *node, const char *state) {
  av_node_mark(node, state);
  av_push(&tree->marked, node);
}

static void set_pending(LazySegmentTree *tree, AvNode *node, int tag) {
  tree->pending.items[av_node_id(node)] = tag;
  av_node_note(node, tag_text(tag));
}

// Add delta to every value under the node: its sum grows by delta per value, and the children are owed delta.
static void apply(LazySegmentTree *tree, AvNode *node, int node_lo, int node_hi, int delta) {
  int old = av_node_value(node);
  av_node_set_value(node, old + delta * (node_hi - node_lo + 1));
  if (node_lo < node_hi) {
    set_pending(tree, node, tree->pending.items[av_node_id(node)] + delta);
  }
}

// Hand the node's tag to its two children, so that their sums are right.
static void push_down(LazySegmentTree *tree, AvNode *node, int node_lo, int node_hi) {
  int tag = tree->pending.items[av_node_id(node)];
  if (tag == 0) {
    return;
  }
  av_notef(tree->t, "Push the tag %s down to both children before going below", tag_text(tag));
  int mid = (node_lo + node_hi) / 2;
  apply(tree, av_node_left(node), node_lo, mid, tag);
  apply(tree, av_node_right(node), mid + 1, node_hi, tag);
  set_pending(tree, node, 0);
}

static void add(LazySegmentTree *tree, AvNode *node, int node_lo, int node_hi, int lo, int hi, int delta) {
  show_span(tree, node_lo, node_hi);
  if (hi < node_lo || node_hi < lo) {
    mark(tree, node, "rejected");  // no overlap: nothing here changes
    return;
  }
  if (lo <= node_lo && node_hi <= hi) {
    mark(tree, node, "path");  // entirely inside: change the sum, leave a tag for the children, stop
    apply(tree, node, node_lo, node_hi, delta);
    return;
  }
  mark(tree, node, "active");  // partly inside: the children must be right before they are changed
  push_down(tree, node, node_lo, node_hi);
  int mid = (node_lo + node_hi) / 2;
  add(tree, av_node_left(node), node_lo, mid, lo, hi, delta);
  add(tree, av_node_right(node), mid + 1, node_hi, lo, hi, delta);
  int left_sum = av_node_value(av_node_left(node));
  int right_sum = av_node_value(av_node_right(node));
  av_node_set_value(node, left_sum + right_sum);
}

static int sum(LazySegmentTree *tree, AvNode *node, int node_lo, int node_hi, int lo, int hi) {
  show_span(tree, node_lo, node_hi);
  if (hi < node_lo || node_hi < lo) {
    mark(tree, node, "rejected");
    return 0;
  }
  if (lo <= node_lo && node_hi <= hi) {
    mark(tree, node, "path");  // its sum already includes its own tag and every tag above it
    return av_node_value(node);
  }
  mark(tree, node, "active");
  push_down(tree, node, node_lo, node_hi);
  int mid = (node_lo + node_hi) / 2;
  int left = sum(tree, av_node_left(node), node_lo, mid, lo, hi);
  int right = sum(tree, av_node_right(node), mid + 1, node_hi, lo, hi);
  return left + right;
}

// Add delta to every one of values[lo..hi].
static void range_add(LazySegmentTree *tree, int lo, int hi, int delta) {
  start(tree, lo, hi);
  av_notef(tree->t, "Add %d to every value from %d to %d", delta, lo, hi);
  add(tree, tree->root, 0, tree->n - 1, lo, hi, delta);
}

// The sum of values[lo..hi], both ends included, with every addition so far.
static int range_sum(LazySegmentTree *tree, int lo, int hi) {
  start(tree, lo, hi);
  int total = sum(tree, tree->root, 0, tree->n - 1, lo, hi);
  av_set(tree->t, "sum", av_int(total));
  return total;
}

static void run(const AvJson *input, AvTracer *t) {
  const AvJson *values = av_get(input, "values");
  LazySegmentTree tree = {t, av_len(values), NULL, NULL, NULL, {0}, {0}};
  tree.values = av_array_json(t, "values", values);
  tree.nodes = av_nodes(t, "tree", "tree");
  av_note(t, "Build: each node gets the sum of its stretch, from its two children");
  tree.root = build(&tree, 0, tree.n - 1);
  av_nodes_pointer(tree.nodes, "root", tree.root);
  av_note(t, "From here on, values keeps the starting values: additions are recorded only in the tree");
  const AvJson *operations = av_get(input, "operations");
  for (int k = 0; k < av_len(operations); k++) {
    const AvJson *operation = av_at(operations, k);
    const char *name = av_at_str(operation, 0);
    int lo = (int)av_at_int(operation, 1);
    int hi = (int)av_at_int(operation, 2);
    if (strcmp(name, "add") == 0) {
      range_add(&tree, lo, hi, (int)av_at_int(operation, 3));
    } else if (strcmp(name, "sum") == 0) {
      range_sum(&tree, lo, hi);
    }
  }
}

ALGOVIZ_TOPIC("trees/lazy-segment-tree", run);
