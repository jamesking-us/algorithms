// A binomial heap: a min-heap kept as a list of binomial trees, merged the way binary numbers are added.
#include "algoviz/topic.h"

typedef AV_VEC(AvNode *) NodeList;

// The number written in base 2.
static const char *binary(int n) {
  const char *digits = "";
  while (n > 0) {
    digits = av_format("%d%s", n % 2, digits);
    n /= 2;
  }
  return digits[0] == '\0' ? "0" : digits;
}

// The children of a node, as a list of its own.
static NodeList children_of(const AvNode *node) {
  NodeList children = {0};
  for (int i = 0; i < av_node_child_count(node); i++) av_push(&children, av_node_child_at(node, i));
  return children;
}

// A min-heap of integers as a forest of binomial trees, at most one of each degree.
//
// The binomial tree B0 is one node; Bk is two copies of B(k-1), the root of one made the first
// child of the root of the other. So Bk has 2^k nodes and its root has k children. A heap of n
// values has a tree Bk exactly when bit k of n is 1. Every tree is heap-ordered: a parent is
// never larger than its children. The roots hang under the heap's head, in increasing degree,
// and each is labelled with its tree's name.
typedef struct {
  AvTracer *t;
  AvNodes *nodes;
  const char *label;
  AvNode *head;
  NodeList roots;
  int size;
} BinomialHeap;

static BinomialHeap binomial_heap_new(AvTracer *t, AvNodes *nodes, const char *label) {
  BinomialHeap heap = {t, nodes, label, av_nodes_create_label(nodes, 0, label), {0}, 0};
  return heap;
}

static void show_size(BinomialHeap *heap) {
  av_set(heap->t, av_format("size of %s", heap->label), av_int(heap->size));
  av_set(heap->t, "in binary", av_str(binary(heap->size)));
}

// Two trees Bk become one B(k+1): the root with the larger key becomes the first child of the other.
static void link_trees(BinomialHeap *heap, AvNode *child, AvNode *root) {
  const int degree = av_node_child_count(root);
  av_notef(heap->t, "Two B%d trees: link them into one B%d, with the smaller key on top", degree, degree + 1);
  NodeList children = {0};
  av_push(&children, child);
  for (int i = 0; i < av_node_child_count(root); i++) av_push(&children, av_node_child_at(root, i));
  av_node_set_children(root, children.items, children.len);
  av_node_note(child, "");
  av_node_note(root, av_format("B%d", av_node_child_count(root)));
}

// Take in the trees of another heap: merge the two root lists by degree, then link equal pairs.
static void unite(BinomialHeap *heap, AvNode *const *others, int count, AvNode *other_head) {
  NodeList merged = {0};
  int i = 0;
  int j = 0;
  while (i < heap->roots.len || j < count) {
    if (j == count ||
        (i < heap->roots.len && av_node_child_count(heap->roots.items[i]) <= av_node_child_count(others[j]))) {
      av_push(&merged, heap->roots.items[i++]);
    } else {
      av_push(&merged, others[j++]);
    }
  }
  heap->roots = merged;
  av_node_set_children(heap->head, heap->roots.items, heap->roots.len);
  if (other_head != NULL) av_nodes_free(heap->nodes, other_head);

  // Now each degree occurs at most twice, or three times when a carry arrives. Walk the list,
  // and wherever two neighbours have the same degree, link them into one tree of the next
  // degree: that tree is the carry.
  i = 0;
  while (i + 1 < heap->roots.len) {
    AvNode *x = heap->roots.items[i];
    AvNode *after = heap->roots.items[i + 1];
    av_nodes_pointer(heap->nodes, "x", x);
    const int degree = av_node_child_count(x);
    if (degree != av_node_child_count(after)) {
      i++;  // a single tree of this degree: the bit is 1, no carry
    } else if (i + 2 < heap->roots.len && av_node_child_count(heap->roots.items[i + 2]) == degree) {
      i++;  // three of this degree: keep the first, link the other two
    } else {
      const int x_key = av_node_value(x);
      const int after_key = av_node_value(after);
      if (x_key <= after_key) {
        link_trees(heap, after, x);
        av_remove(&heap->roots, i + 1);
      } else {
        link_trees(heap, x, after);
        av_remove(&heap->roots, i);
      }
      av_node_set_children(heap->head, heap->roots.items, heap->roots.len);
    }
  }
  av_nodes_drop(heap->nodes, "x");
}

// A new value is a heap of one node, B0: add it as binary numbers are added, carrying.
static void insert(BinomialHeap *heap, int key) {
  AvNode *node = av_nodes_create(heap->nodes, key);
  av_node_note(node, "B0");
  unite(heap, &node, 1, NULL);
  heap->size++;
  show_size(heap);
}

// The root with the smallest key: the minimum is always a root.
static AvNode *minimum(BinomialHeap *heap) {
  AvNode *best = NULL;
  int best_key = 0;
  for (int i = 0; i < heap->roots.len; i++) {
    AvNode *root = heap->roots.items[i];
    const int key = av_node_value(root);
    if (best == NULL || key < best_key) {
      best = root;
      best_key = key;
      av_nodes_pointer(heap->nodes, "min", best);
    }
  }
  return best;
}

// Remove the smallest root. Its children, youngest first, form a heap of their own: add it back.
static bool extract_min(BinomialHeap *heap) {
  if (heap->roots.len == 0) {
    av_note(heap->t, "The heap is empty: nothing to extract");
    return false;
  }
  AvNode *best = minimum(heap);
  const int key = av_node_peek(best);
  av_set(heap->t, "extracted", av_int(key));
  for (int i = 0; i < heap->roots.len; i++) {
    if (heap->roots.items[i] == best) {
      av_remove(&heap->roots, i);
      break;
    }
  }
  av_node_set_children(heap->head, heap->roots.items, heap->roots.len);
  // The children of a Bk root are B(k-1), ..., B0: reversed, they are a heap in increasing degree.
  NodeList children = children_of(best);
  for (int a = 0, b = children.len - 1; a < b; a++, b--) {
    AvNode *swap = children.items[a];
    children.items[a] = children.items[b];
    children.items[b] = swap;
  }
  AvNode *rest = av_nodes_create_label(heap->nodes, 0, "H'");
  av_node_set_children(best, NULL, 0);
  av_node_set_children(rest, children.items, children.len);
  for (int k = 0; k < children.len; k++) av_node_note(children.items[k], av_format("B%d", k));
  av_nodes_free(heap->nodes, best);
  heap->size--;
  unite(heap, children.items, children.len, rest);
  show_size(heap);
  return true;
}

static void run(const AvJson *input, AvTracer *t) {
  AvNodes *nodes = av_nodes(t, "heap", "tree");
  const bool two = av_has(input, "second");
  BinomialHeap heap = binomial_heap_new(t, nodes, two ? "H1" : "H");
  const AvJson *first = av_get(input, "first");
  for (int k = 0; k < av_len(first); k++) insert(&heap, (int)av_at_int(first, k));
  BinomialHeap other_heap;
  BinomialHeap *other = NULL;
  if (two) {
    other_heap = binomial_heap_new(t, nodes, "H2");
    other = &other_heap;
    const AvJson *second = av_get(input, "second");
    for (int k = 0; k < av_len(second); k++) insert(other, (int)av_at_int(second, k));
  }
  const AvJson *operations = av_get(input, "operations");
  for (int k = 0; k < av_len(operations); k++) {
    const AvJson *operation = av_at(operations, k);
    const char *name = av_at_str(operation, 0);
    if (strcmp(name, "insert") == 0) {
      insert(&heap, (int)av_at_int(operation, 1));
    } else if (strcmp(name, "extract_min") == 0) {
      extract_min(&heap);
    } else if (strcmp(name, "union") == 0 && other != NULL) {
      av_notef(t, "Union: %d values join %d, as %s + %s in binary", other->size, heap.size, binary(other->size),
               binary(heap.size));
      unite(&heap, other->roots.items, other->roots.len, other->head);
      heap.size += other->size;
      show_size(&heap);
    }
  }
}

ALGOVIZ_TOPIC("trees/binomial-heap", run);
