// A skew heap: a self-adjusting min-heap that merges along right spines and always swaps children.
#include "algoviz/topic.h"

// A min-heap of integers as a heap-ordered binary tree, with no balance information at all.
//
// Merge walks down the right spines of the two heaps, as a leftist heap does, but instead of
// checking which side is shorter it swaps the children of every node on the way. A long
// right spine can appear, but merging along it swaps it over to the left, so a run of
// operations costs O(log n) each on average. On screen, each right subtree is cut off while
// it is merged, so the heaps waiting to be merged stand apart.
typedef struct {
  AvTracer *t;
  AvNodes *nodes;
  const char *name;     // labels the numbers shown
  const char *pointer;  // the tag on the root
  AvNode *root;
  int size;
} SkewHeap;

// Merge two heaps: the smaller root stays on top, its right subtree merges with the other heap, and the children swap.
static AvNode *merge(SkewHeap *heap, AvNode *a, AvNode *b) {
  if (a == NULL) return b;
  if (b == NULL) return a;
  av_enter_with(heap->t, "merge", {"a", av_int(av_node_peek(a))}, {"b", av_int(av_node_peek(b))});
  const int a_key = av_node_value(a);
  const int b_key = av_node_value(b);
  if (b_key < a_key) {
    AvNode *swap = a;  // a is the root with the smaller key
    a = b;
    b = swap;
  }
  AvNode *rest = av_node_right(a);
  if (rest != NULL) {
    av_node_set_right(a, NULL);  // cut the right subtree off: it merges with b
  }
  AvNode *merged = merge(heap, rest, b);
  AvNode *left = av_node_left(a);
  av_node_set_left(a, merged);  // swap the children: the merged heap goes on the left,
  if (left != NULL) {
    av_node_set_right(a, left);  // and the old left subtree moves right
  }
  av_exit(heap->t);
  return a;
}

// Point at the root, and show the size and the length of the right spine.
static void show(SkewHeap *heap) {
  av_nodes_pointer(heap->nodes, heap->pointer, heap->root);
  int spine = 0;
  for (AvNode *node = heap->root; node != NULL; node = av_node_right(node)) spine++;
  av_set(heap->t, av_format("size of %s", heap->name), av_int(heap->size));
  av_set(heap->t, av_format("right spine of %s", heap->name), av_int(spine));
}

// A new key is a heap of one node: merge it in.
static void insert(SkewHeap *heap, int key) {
  AvNode *node = av_nodes_create(heap->nodes, key);
  heap->root = merge(heap, heap->root, node);
  heap->size++;
  show(heap);
}

// Remove the root, the smallest key, and merge its two subtrees.
static bool extract_min(SkewHeap *heap, int *out) {
  if (heap->root == NULL) {
    av_note(heap->t, "The heap is empty: nothing to extract");
    return false;
  }
  AvNode *top = heap->root;
  int key = av_node_peek(top);
  av_set(heap->t, "extracted", av_int(key));
  AvNode *left = av_node_left(top);
  AvNode *right = av_node_right(top);
  av_nodes_free(heap->nodes, top);
  heap->root = merge(heap, left, right);
  heap->size--;
  show(heap);
  *out = key;
  return true;
}

// Take in every key of another heap, with one merge.
static void unite(SkewHeap *heap, SkewHeap *other) {
  av_notef(heap->t, "Merge the two heaps, %d and %d keys, along their right spines", heap->size, other->size);
  av_nodes_drop(heap->nodes, other->pointer);
  heap->root = merge(heap, heap->root, other->root);
  heap->size += other->size;
  other->root = NULL;
  other->size = 0;
  av_set(heap->t, av_format("size of %s", other->name), av_null());
  av_set(heap->t, av_format("right spine of %s", other->name), av_null());
  show(heap);
}

static void run(const AvJson *input, AvTracer *t) {
  AvNodes *nodes = av_nodes(t, "heap", "tree");
  const bool two = av_has(input, "second");
  SkewHeap heap = {t, nodes, two ? "H1" : "H", "root", NULL, 0};
  const AvJson *first = av_get(input, "first");
  for (int k = 0; k < av_len(first); k++) insert(&heap, (int)av_at_int(first, k));
  SkewHeap other = {t, nodes, "H2", "H2", NULL, 0};
  if (two) {
    const AvJson *second = av_get(input, "second");
    for (int k = 0; k < av_len(second); k++) insert(&other, (int)av_at_int(second, k));
  }
  const AvJson *operations = av_get(input, "operations");
  int key;
  for (int k = 0; k < av_len(operations); k++) {
    const AvJson *operation = av_at(operations, k);
    const char *name = av_at_str(operation, 0);
    if (strcmp(name, "insert") == 0) {
      insert(&heap, (int)av_at_int(operation, 1));
    } else if (strcmp(name, "extract_min") == 0) {
      extract_min(&heap, &key);
    } else if (strcmp(name, "union") == 0 && two) {
      unite(&heap, &other);
    }
  }
}

ALGOVIZ_TOPIC("trees/skew-heap", run);
