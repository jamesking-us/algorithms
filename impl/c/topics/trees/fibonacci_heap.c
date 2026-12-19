// A Fibonacci heap: a lazy min-heap that tidies up only when the minimum is taken out.
#include "algoviz/topic.h"

typedef AV_VEC(AvNode *) NodeList;
typedef AV_VEC(bool) Bools;

// A min-heap of distinct integers as a list of heap-ordered trees, the root list.
//
// Insert only adds a one-node tree to the root list. Extract-min does the postponed work: it
// consolidates the roots until no two have the same degree. Decrease-key cuts a node that has
// become smaller than its parent and makes it a root; a parent that loses a second child is cut as
// well, which keeps every tree bushy. A node that has lost one child is marked, and drawn black.
typedef struct {
  AvTracer *t;
  AvNodes *nodes;
  AvNode *head;
  NodeList roots;
  AvNode *min;
  NodeList parent;  // by node number
  Bools marked;
  AvInts keys;  // to find the node an operation names: keys[k] is held by by_key[k]
  NodeList by_key;
  int size;
} FibonacciHeap;

// The children of a node, as a list of its own.
static NodeList children_of(const AvNode *node) {
  NodeList children = {0};
  for (int i = 0; i < av_node_child_count(node); i++) av_push(&children, av_node_child_at(node, i));
  return children;
}

static int index_of(const NodeList *list, const AvNode *node) {
  for (int i = 0; i < list->len; i++) {
    if (list->items[i] == node) return i;
  }
  return -1;
}

static void forget_key(FibonacciHeap *heap, int key) {
  int k = av_ints_index(&heap->keys, key);
  if (k >= 0) {
    av_remove(&heap->keys, k);
    av_remove(&heap->by_key, k);
  }
}

static void remember_key(FibonacciHeap *heap, int key, AvNode *node) {
  forget_key(heap, key);
  av_push(&heap->keys, key);
  av_push(&heap->by_key, node);
}

static void show_size(FibonacciHeap *heap) {
  av_set(heap->t, "size", av_int(heap->size));
  av_set(heap->t, "roots", av_int(heap->roots.len));
}

static void set_min(FibonacciHeap *heap, AvNode *x) {
  heap->min = x;
  av_nodes_pointer(heap->nodes, "min", x);
}

static void unmark(FibonacciHeap *heap, AvNode *x) {
  if (heap->marked.items[av_node_id(x)]) {
    heap->marked.items[av_node_id(x)] = false;
    av_node_colour(x, "");
  }
}

// Root y, with the larger key, becomes the last child of root x.
static void link_trees(FibonacciHeap *heap, AvNode *y, AvNode *x) {
  av_remove(&heap->roots, index_of(&heap->roots, y));
  NodeList children = children_of(x);
  av_push(&children, y);
  av_node_set_children(x, children.items, children.len);
  av_node_set_children(heap->head, heap->roots.items, heap->roots.len);
  heap->parent.items[av_node_id(y)] = x;
  unmark(heap, y);
}

// Link roots of equal degree until every degree occurs once. A[d] is the root of degree d seen so far.
static void consolidate(FibonacciHeap *heap) {
  av_note(heap->t, "Consolidate: link roots of the same degree until no two are left");
  NodeList table = {0};
  NodeList snapshot = {0};
  for (int k = 0; k < heap->roots.len; k++) av_push(&snapshot, heap->roots.items[k]);
  for (int k = 0; k < snapshot.len; k++) {
    AvNode *w = snapshot.items[k];
    av_nodes_pointer(heap->nodes, "w", w);
    AvNode *x = w;
    int d = av_node_child_count(x);
    while (d < table.len && table.items[d] != NULL) {
      AvNode *y = table.items[d];
      const int x_key = av_node_value(x);
      const int y_key = av_node_value(y);
      if (y_key < x_key) {
        AvNode *swap = x;
        x = y;
        y = swap;
      }
      link_trees(heap, y, x);
      table.items[d] = NULL;
      av_nodes_drop(heap->nodes, av_format("A[%d]", d));
      d++;
    }
    while (table.len <= d) av_push(&table, NULL);
    table.items[d] = x;
    av_nodes_pointer(heap->nodes, av_format("A[%d]", d), x);
  }
  av_nodes_drop(heap->nodes, "w");
  for (int d = 0; d < table.len; d++) {
    if (table.items[d] != NULL) av_nodes_drop(heap->nodes, av_format("A[%d]", d));
  }
  // The new minimum is one of the few roots left.
  AvNode *best = heap->roots.items[0];
  int best_key = av_node_value(best);
  for (int k = 1; k < heap->roots.len; k++) {
    const int key = av_node_value(heap->roots.items[k]);
    if (key < best_key) {
      best = heap->roots.items[k];
      best_key = key;
    }
  }
  set_min(heap, best);
}

// Move x, with its subtree, from under p to the root list.
static void cut(FibonacciHeap *heap, AvNode *x, AvNode *p) {
  NodeList rest = {0};
  for (int i = 0; i < av_node_child_count(p); i++) {
    AvNode *child = av_node_child_at(p, i);
    if (child != x) av_push(&rest, child);
  }
  av_node_set_children(p, rest.items, rest.len);
  av_push(&heap->roots, x);
  av_node_set_children(heap->head, heap->roots.items, heap->roots.len);
  heap->parent.items[av_node_id(x)] = NULL;
  unmark(heap, x);
}

// y has just lost a child. The first time, mark it; the second time, cut it too and go up.
static void cascading_cut(FibonacciHeap *heap, AvNode *y) {
  AvNode *z = heap->parent.items[av_node_id(y)];
  if (z == NULL) return;  // a root may lose any number of children
  if (!heap->marked.items[av_node_id(y)]) {
    heap->marked.items[av_node_id(y)] = true;
    av_node_colour(y, "black");
    av_notef(heap->t, "%d has lost a child: mark it", av_node_peek(y));
  } else {
    av_notef(heap->t, "%d was marked and has lost a second child: cut it too", av_node_peek(y));
    cut(heap, y, z);
    cascading_cut(heap, z);
  }
}

// Add a one-node tree to the root list, and nothing more.
static void insert(FibonacciHeap *heap, int key) {
  AvNode *x = av_nodes_create(heap->nodes, key);
  while (heap->parent.len < av_node_id(x) + 1) av_push(&heap->parent, NULL);
  while (heap->marked.len < av_node_id(x) + 1) av_push(&heap->marked, false);
  remember_key(heap, key, x);
  av_push(&heap->roots, x);
  av_node_set_children(heap->head, heap->roots.items, heap->roots.len);
  if (heap->min == NULL) {
    set_min(heap, x);
  } else {
    const int x_key = av_node_value(x);
    const int min_key = av_node_value(heap->min);
    if (x_key < min_key) set_min(heap, x);
  }
  heap->size++;
  show_size(heap);
}

// Take out the minimum root, make its children roots, then consolidate.
static void extract_min(FibonacciHeap *heap) {
  AvNode *z = heap->min;
  if (z == NULL) {
    av_note(heap->t, "The heap is empty: nothing to extract");
    return;
  }
  const int key = av_node_peek(z);
  av_set(heap->t, "extracted", av_int(key));
  forget_key(heap, key);
  const NodeList children = children_of(z);
  av_node_set_children(z, NULL, 0);
  for (int k = 0; k < children.len; k++) {
    heap->parent.items[av_node_id(children.items[k])] = NULL;
    unmark(heap, children.items[k]);
  }
  int place = index_of(&heap->roots, z);
  av_remove(&heap->roots, place);
  for (int k = 0; k < children.len; k++) av_insert(&heap->roots, place + k, children.items[k]);
  av_node_set_children(heap->head, heap->roots.items, heap->roots.len);
  av_nodes_free(heap->nodes, z);
  heap->size--;
  if (heap->roots.len > 0) {
    consolidate(heap);
  } else {
    set_min(heap, NULL);
  }
  show_size(heap);
}

// Lower a key. If it is now smaller than its parent's, cut it off and make it a root.
static void decrease_key(FibonacciHeap *heap, int key, int smaller) {
  int k = av_ints_index(&heap->keys, key);
  if (k < 0) av_fail("no node holds the key %d", key);
  AvNode *x = heap->by_key.items[k];
  forget_key(heap, key);
  remember_key(heap, smaller, x);
  av_node_set_value(x, smaller);
  AvNode *p = heap->parent.items[av_node_id(x)];
  if (p != NULL) {
    const int parent_key = av_node_value(p);
    if (smaller < parent_key) {
      av_notef(heap->t, "%d is now smaller than its parent %d: cut it off", smaller, parent_key);
      cut(heap, x, p);
      cascading_cut(heap, p);
    } else {
      av_notef(heap->t, "%d is not smaller than its parent %d: the order holds, nothing moves", smaller, parent_key);
    }
  }
  const int min_key = av_node_value(heap->min);
  if (smaller < min_key) set_min(heap, x);
  show_size(heap);
}

static void run(const AvJson *input, AvTracer *t) {
  AvNodes *nodes = av_nodes(t, "heap", "tree");
  FibonacciHeap heap = {t, nodes, av_nodes_create_label(nodes, 0, "H"), {0}, NULL, {0}, {0}, {0}, {0}, 0};
  const AvJson *operations = av_get(input, "operations");
  for (int k = 0; k < av_len(operations); k++) {
    const AvJson *operation = av_at(operations, k);
    const char *name = av_at_str(operation, 0);
    if (strcmp(name, "insert") == 0) {
      insert(&heap, (int)av_at_int(operation, 1));
    } else if (strcmp(name, "extract_min") == 0) {
      extract_min(&heap);
    } else if (strcmp(name, "decrease") == 0) {
      decrease_key(&heap, (int)av_at_int(operation, 1), (int)av_at_int(operation, 2));
    }
  }
}

ALGOVIZ_TOPIC("trees/fibonacci-heap", run);
