// An interval tree: a binary search tree of intervals in which every node knows the largest end point below it.
#include "algoviz/topic.h"

enum { LOW = 0, HIGH = 1 };  // where a node keeps the two ends of its interval

typedef AV_VEC(AvNode *) NodeList;

// How an interval is written in captions.
static const char *show(int low, int high) { return av_format("[%d, %d]", low, high); }

// Closed intervals `[low, high]` of integers, with queries for the ones that overlap a given interval.
//
// The tree is a binary search tree ordered by `low` (and by `high` among equal lows). Each
// node also stores `max`: the largest `high` among the intervals in its subtree. That one
// number lets a query rule out a whole subtree without looking inside it.
//
// Nothing here rebalances the tree: the intervals are expected in an order that keeps it
// shallow. A real one adds `max` to a red-black tree and repairs it in every rotation.
typedef struct {
  AvTracer *t;
  AvNodes *nodes;
  AvNode *root;
  AvInts maxes;     // the largest end point in each node's subtree, by node id
  NodeList marked;  // nodes still marked by the last query
} IntervalTree;

static int max_of(const IntervalTree *tree, const AvNode *node) { return tree->maxes.items[av_node_id(node)]; }

// A new leaf holding the two ends of its interval. The largest end point below it is its own.
static AvNode *create(IntervalTree *tree, int low, int high) {
  av_push(&tree->maxes, high);
  AvNode *node = av_nodes_create_keys(tree->nodes, ((int[]){low, high}), 2);
  av_node_note(node, av_format("max %d", high));
  return node;
}

// Mark a node whose interval is part of the answer.
static void accept(IntervalTree *tree, AvNode *node) {
  av_node_mark(node, "path");
  av_push(&tree->marked, node);
}

// Mark the top of a subtree that a query ruled out without entering it.
static void reject(IntervalTree *tree, AvNode *node) {
  av_node_mark(node, "rejected");
  av_push(&tree->marked, node);
}

// Remove the marks the last query left.
static void clear_marks(IntervalTree *tree) {
  for (int k = 0; k < tree->marked.len; k++) {
    av_node_mark(tree->marked.items[k], "idle");
  }
  tree->marked.len = 0;
}

// Add an interval as a leaf and raise `max` on the way back up. False if it was already there.
static bool insert(IntervalTree *tree, int low, int high) {
  clear_marks(tree);
  if (tree->root == NULL) {
    tree->root = create(tree, low, high);
    av_nodes_pointer(tree->nodes, "root", tree->root);
    return true;
  }
  // Walk down as in any binary search tree, remembering the path.
  NodeList path = {0};
  bool goes_left = false;
  AvNode *cur = tree->root;
  while (cur != NULL) {
    av_nodes_pointer(tree->nodes, "cur", cur);
    int start = av_node_key(cur, LOW);
    int end = av_node_peek_key(cur, HIGH);
    if (low == start && high == end) {
      av_nodes_drop(tree->nodes, "cur");
      return false;
    }
    av_push(&path, cur);
    goes_left = low < start || (low == start && high < end);
    cur = goes_left ? av_node_left(cur) : av_node_right(cur);
  }
  AvNode *node = create(tree, low, high);
  if (goes_left) {
    av_node_set_left(av_last(&path), node);
  } else {
    av_node_set_right(av_last(&path), node);
  }
  av_nodes_drop(tree->nodes, "cur");

  // Every node on the path has the new interval below it. Once one already reaches as far, so do all above it.
  while (path.len > 0 && max_of(tree, av_last(&path)) < high) {
    AvNode *above = av_pop(&path);
    tree->maxes.items[av_node_id(above)] = high;
    av_node_note(above, av_format("max %d", high));
  }
  return true;
}

// One stored interval that overlaps `[low, high]`, or NULL. A single walk down the tree.
static AvNode *find_overlap(IntervalTree *tree, int low, int high) {
  clear_marks(tree);
  if (tree->root == NULL) {
    return NULL;
  }
  av_set(tree->t, "query", av_str(show(low, high)));
  AvNode *cur = tree->root;
  AvNode *found = NULL;
  while (cur != NULL && found == NULL) {
    av_nodes_pointer(tree->nodes, "cur", cur);
    int start = av_node_key(cur, LOW);
    int end = av_node_key(cur, HIGH);
    if (start <= high && low <= end) {
      found = cur;
    } else if (av_node_left(cur) != NULL && max_of(tree, av_node_left(cur)) >= low) {
      // Something on the left ends at or after `low`. If even that does not overlap, it starts
      // after `high`, and everything on the right starts later still.
      if (av_node_right(cur) != NULL) {
        av_notef(tree->t,
                 "The left subtree reaches %d, as far as the query: if nothing there overlaps, nothing on the right "
                 "can, so the right subtree is skipped",
                 max_of(tree, av_node_left(cur)));
        reject(tree, av_node_right(cur));
      }
      cur = av_node_left(cur);
    } else {
      if (av_node_left(cur) != NULL) {
        av_notef(tree->t, "The left subtree reaches only %d: every interval there ends before %d, so the whole subtree is skipped",
                 max_of(tree, av_node_left(cur)), low);
        reject(tree, av_node_left(cur));
      }
      cur = av_node_right(cur);
    }
  }
  if (found != NULL) {
    av_notef(tree->t, "%s overlaps %s", show(av_node_peek_key(found, LOW), av_node_peek_key(found, HIGH)),
             show(low, high));
    accept(tree, found);
  } else {
    av_notef(tree->t, "The walk fell off the tree: nothing overlaps %s", show(low, high));
  }
  av_nodes_drop(tree->nodes, "cur");
  return found;
}

// Add the overlapping intervals of this subtree to `found`, in order, skipping what cannot overlap.
static void collect(IntervalTree *tree, AvNode *node, int low, int high, NodeList *found) {
  if (node == NULL) {
    return;
  }
  if (max_of(tree, node) < low) {
    av_notef(tree->t, "The subtree under %s reaches only %d: every interval in it ends before %d, so it is skipped",
             show(av_node_peek_key(node, LOW), av_node_peek_key(node, HIGH)), max_of(tree, node), low);
    reject(tree, node);
    return;
  }
  collect(tree, av_node_left(node), low, high, found);
  av_nodes_pointer(tree->nodes, "cur", node);
  int start = av_node_key(node, LOW);
  int end = av_node_key(node, HIGH);
  if (start <= high && low <= end) {
    accept(tree, node);
    av_push(found, node);
  }
  if (start <= high) {
    collect(tree, av_node_right(node), low, high, found);
  } else if (av_node_right(node) != NULL) {
    av_notef(tree->t, "%s starts after %d, and everything to its right starts later still: the right subtree is skipped",
             show(start, end), high);
    reject(tree, av_node_right(node));
  }
}

// Every stored interval that overlaps `[low, high]`, in increasing order of `low`.
static NodeList find_all(IntervalTree *tree, int low, int high) {
  clear_marks(tree);
  NodeList found = {0};
  if (tree->root == NULL) {
    return found;
  }
  av_set(tree->t, "query", av_str(show(low, high)));
  collect(tree, tree->root, low, high, &found);
  av_nodes_drop(tree->nodes, "cur");
  av_set(tree->t, "overlaps", av_int(found.len));
  return found;
}

static void run(const AvJson *input, AvTracer *t) {
  IntervalTree tree = {t, av_nodes(t, "tree", "tree"), NULL, {0}, {0}};
  const AvJson *operations = av_get(input, "operations");
  for (int k = 0; k < av_len(operations); k++) {
    const AvJson *operation = av_at(operations, k);
    const char *name = av_at_str(operation, 0);
    int low = (int)av_at_int(operation, 1);
    int high = (int)av_at_int(operation, 2);
    if (strcmp(name, "insert") == 0) {
      insert(&tree, low, high);
    } else if (strcmp(name, "find_overlap") == 0) {
      find_overlap(&tree, low, high);
    } else if (strcmp(name, "find_all") == 0) {
      find_all(&tree, low, high);
    }
  }
}

ALGOVIZ_TOPIC("trees/interval-tree", run);
