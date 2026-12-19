// A pairing heap: a min-heap as one multiway tree, tidied up by pairing the root's children when the root is removed.
#include "algoviz/topic.h"

typedef AV_VEC(AvNode *) NodeList;

// A min-heap of distinct integers as one heap-ordered tree in which a node may have any number of children.
//
// Two trees meld in one comparison: the root with the larger key becomes the first child of
// the other. Insert and decrease-key are a meld each. Delete-min removes the root and must
// meld its children back into one tree, which it does in two passes: meld them in pairs from
// left to right, then meld the results from right to left. The tree hangs under the head H;
// while the root is being replaced, the trees waiting to be melded hang there side by side.
typedef struct {
  AvTracer *t;
  AvNodes *nodes;
  AvNode *head;
  AvNode *root;
  NodeList parent;  // by node number
  AvInts keys;      // to find the node an operation names: keys[k] is held by by_key[k]
  NodeList by_key;
  int size;
} PairingHeap;

// The children of a node, as a list of its own.
static NodeList children_of(const AvNode *node) {
  NodeList children = {0};
  for (int i = 0; i < av_node_child_count(node); i++) av_push(&children, av_node_child_at(node, i));
  return children;
}

static AvNode **parent_of(PairingHeap *heap, const AvNode *node) { return &heap->parent.items[av_node_id(node)]; }

static void forget_key(PairingHeap *heap, int key) {
  int k = av_ints_index(&heap->keys, key);
  if (k >= 0) {
    av_remove(&heap->keys, k);
    av_remove(&heap->by_key, k);
  }
}

static void remember_key(PairingHeap *heap, int key, AvNode *node) {
  forget_key(heap, key);
  av_push(&heap->keys, key);
  av_push(&heap->by_key, node);
}

// Two trees become one: the root with the larger key becomes the first child of the other.
static AvNode *meld(PairingHeap *heap, AvNode *a, AvNode *b) {
  const int a_key = av_node_value(a);
  const int b_key = av_node_value(b);
  if (b_key < a_key) {
    AvNode *swap = a;
    a = b;
    b = swap;
  }
  NodeList children = {0};
  av_push(&children, b);
  for (int i = 0; i < av_node_child_count(a); i++) av_push(&children, av_node_child_at(a, i));
  av_node_set_children(a, children.items, children.len);
  *parent_of(heap, b) = a;
  return a;
}

static void set_root(PairingHeap *heap, AvNode *root) {
  heap->root = root;
  if (root == NULL) {
    av_node_set_children(heap->head, NULL, 0);
  } else {
    av_node_set_children(heap->head, &root, 1);
  }
  av_nodes_pointer(heap->nodes, "root", root);
}

// A new key is a tree of one node: meld it with the root.
static void insert(PairingHeap *heap, int key) {
  AvNode *node = av_nodes_create(heap->nodes, key);
  av_push(&heap->parent, NULL);
  remember_key(heap, key, node);
  if (heap->root == NULL) {
    set_root(heap, node);
  } else {
    av_node_set_children(heap->head, ((AvNode *[]){heap->root, node}), 2);
    set_root(heap, meld(heap, heap->root, node));
  }
  heap->size++;
  av_set(heap->t, "size", av_int(heap->size));
}

// Lower a key. Unless the node is the root, cut it out with its subtree and meld that with the root.
static void decrease_key(PairingHeap *heap, int key, int smaller) {
  int k = av_ints_index(&heap->keys, key);
  if (k < 0) av_fail("no node holds the key %d", key);
  AvNode *x = heap->by_key.items[k];
  forget_key(heap, key);
  remember_key(heap, smaller, x);
  av_node_set_value(x, smaller);
  AvNode *p = *parent_of(heap, x);
  if (p == NULL) {
    return;  // the root only gets smaller: the order holds
  }
  av_notef(heap->t, "Cut %d from its parent %d and meld it with the root", smaller, av_node_peek(p));
  NodeList siblings = children_of(p);
  for (int i = 0; i < siblings.len; i++) {
    if (siblings.items[i] == x) {
      av_remove(&siblings, i);
      break;
    }
  }
  av_node_set_children(p, siblings.items, siblings.len);
  *parent_of(heap, x) = NULL;
  av_node_set_children(heap->head, ((AvNode *[]){heap->root, x}), 2);
  set_root(heap, meld(heap, heap->root, x));
}

// Remove the root, then meld its children back into one tree in two passes.
static bool extract_min(PairingHeap *heap, int *out) {
  if (heap->root == NULL) {
    av_note(heap->t, "The heap is empty: nothing to extract");
    return false;
  }
  AvNode *top = heap->root;
  const int key = av_node_peek(top);
  av_set(heap->t, "extracted", av_int(key));
  forget_key(heap, key);
  NodeList trees = children_of(top);
  av_node_set_children(top, NULL, 0);
  av_node_set_children(heap->head, trees.items, trees.len);
  av_nodes_free(heap->nodes, top);
  for (int k = 0; k < trees.len; k++) *parent_of(heap, trees.items[k]) = NULL;
  heap->size--;
  av_set(heap->t, "size", av_int(heap->size));
  *out = key;
  if (trees.len <= 1) {
    set_root(heap, trees.len == 0 ? NULL : trees.items[0]);  // nothing to pair
    return true;
  }

  // First pass, left to right: meld the first two trees, then the next two, and so on.
  av_notef(heap->t, "First pass: meld the %d subtrees in pairs, from left to right", trees.len);
  NodeList paired = {0};
  int i = 0;
  while (i + 1 < trees.len) {
    av_nodes_pointer(heap->nodes, "a", trees.items[i]);
    av_nodes_pointer(heap->nodes, "b", trees.items[i + 1]);
    av_push(&paired, meld(heap, trees.items[i], trees.items[i + 1]));
    NodeList waiting = {0};
    for (int k = 0; k < paired.len; k++) av_push(&waiting, paired.items[k]);
    for (int k = i + 2; k < trees.len; k++) av_push(&waiting, trees.items[k]);
    av_node_set_children(heap->head, waiting.items, waiting.len);
    i += 2;
  }
  if (i < trees.len) {
    av_push(&paired, trees.items[i]);  // an odd one out waits for the second pass
  }
  av_nodes_drop(heap->nodes, "a");
  av_nodes_drop(heap->nodes, "b");

  // Second pass, right to left: meld each tree into the one built from those after it.
  av_notef(heap->t, "Second pass: meld the %d trees into one, from right to left", paired.len);
  AvNode *whole = av_pop(&paired);
  while (paired.len > 0) {
    av_nodes_pointer(heap->nodes, "a", av_last(&paired));
    av_nodes_pointer(heap->nodes, "b", whole);
    AvNode *next = av_pop(&paired);
    whole = meld(heap, next, whole);
    NodeList waiting = {0};
    for (int k = 0; k < paired.len; k++) av_push(&waiting, paired.items[k]);
    av_push(&waiting, whole);
    av_node_set_children(heap->head, waiting.items, waiting.len);
  }
  av_nodes_drop(heap->nodes, "a");
  av_nodes_drop(heap->nodes, "b");
  set_root(heap, whole);
  return true;
}

static void run(const AvJson *input, AvTracer *t) {
  AvNodes *nodes = av_nodes(t, "heap", "tree");
  PairingHeap heap = {t, nodes, av_nodes_create_label(nodes, 0, "H"), NULL, {0}, {0}, {0}, 0};
  av_push(&heap.parent, NULL);  // the head's own entry
  const AvJson *operations = av_get(input, "operations");
  int key;
  for (int k = 0; k < av_len(operations); k++) {
    const AvJson *operation = av_at(operations, k);
    const char *name = av_at_str(operation, 0);
    if (strcmp(name, "insert") == 0) {
      insert(&heap, (int)av_at_int(operation, 1));
    } else if (strcmp(name, "extract_min") == 0) {
      extract_min(&heap, &key);
    } else if (strcmp(name, "decrease") == 0) {
      decrease_key(&heap, (int)av_at_int(operation, 1), (int)av_at_int(operation, 2));
    }
  }
}

ALGOVIZ_TOPIC("trees/pairing-heap", run);
