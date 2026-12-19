// A d-ary min-heap: a complete tree in an array in which every node has up to d children.
#include "algoviz/topic.h"

typedef AV_VEC(AvNode *) NodeList;

// A min-heap of integers with a fixed capacity. The children of items[i] are items[d*i+1] to items[d*i+d].
//
// The array is the heap. The tree below it draws the same values in the same places, so
// that the shape is visible: node i of the tree always shows items[i].
typedef struct {
  AvTracer *t;
  int d;
  int capacity;
  int size;
  AvArray *items;
  AvNodes *tree;
  NodeList shown;
} DAryHeap;

static int parent(const DAryHeap *heap, int i) { return (i - 1) / heap->d; }
static int first_child(const DAryHeap *heap, int i) { return heap->d * i + 1; }

// The children of a node, as a list of its own.
static NodeList children_of(const AvNode *node) {
  NodeList children = {0};
  for (int i = 0; i < av_node_child_count(node); i++) av_push(&children, av_node_child_at(node, i));
  return children;
}

// Swap two slots of the array, and the two values the tree shows for them.
static void exchange(DAryHeap *heap, int i, int j) {
  av_array_swap(heap->items, i, j);
  av_node_set_value(heap->shown.items[i], av_array_peek(heap->items, i));
  av_node_set_value(heap->shown.items[j], av_array_peek(heap->items, j));
}

// Draw slot i in the tree, as the last child of its parent.
static void grow(DAryHeap *heap, int i) {
  AvNode *node = av_nodes_create(heap->tree, av_array_peek(heap->items, i));
  av_node_note(node, av_format("[%d]", i));
  av_push(&heap->shown, node);
  if (i > 0) {
    AvNode *above = heap->shown.items[parent(heap, i)];
    NodeList children = children_of(above);
    av_push(&children, node);
    av_node_set_children(above, children.items, children.len);
  }
}

// Take slot i, the last one, out of the tree.
static void shrink(DAryHeap *heap, int i) {
  AvNode *node = av_pop(&heap->shown);
  if (i > 0) {
    AvNode *above = heap->shown.items[parent(heap, i)];
    NodeList children = children_of(above);
    children.len--;
    av_node_set_children(above, children.items, children.len);
  }
  av_nodes_free(heap->tree, node);
}

// The size, and the number of levels the tree needs for it.
static void show_size(DAryHeap *heap) {
  av_set(heap->t, "size", av_int(heap->size));
  int levels = 0;
  int full = 0;  // how many slots the first `levels` levels hold
  int width = 1;
  while (full < heap->size) {
    full += width;
    width *= heap->d;
    levels++;
  }
  av_set(heap->t, "levels", av_int(levels));
}

// Let items[i] rise while it is smaller than its parent.
static void sift_up(DAryHeap *heap, int i) {
  while (i > 0) {
    int above = parent(heap, i);
    if (!av_array_less(heap->items, i, above)) {
      break;
    }
    exchange(heap, i, above);
    i = above;
  }
}

// Let items[i] sink until none of its children is smaller. Finding the smallest child takes d - 1 comparisons.
static void sift_down(DAryHeap *heap, int i) {
  while (first_child(heap, i) < heap->size) {
    int first = first_child(heap, i);
    int last = (first + heap->d < heap->size ? first + heap->d : heap->size) - 1;
    av_array_range(heap->items, "children", first, last);
    int best = first;
    for (int child = first + 1; child <= last; child++) {
      if (av_array_less(heap->items, child, best)) {
        best = child;
      }
    }
    if (!av_array_less(heap->items, best, i)) {
      break;
    }
    exchange(heap, i, best);
    i = best;
  }
  av_array_range(heap->items, "children", 1, 0);
}

// Floyd's construction: sift down every parent, from the last one back to the root.
static void heapify(DAryHeap *heap) {
  av_note(heap->t, "Heapify: sift down every parent, from the last one back to the root");
  for (int i = parent(heap, heap->size - 1); i >= 0; i--) {
    sift_down(heap, i);
  }
}

// Start with the given values, in any order, and arrange them as a heap.
static DAryHeap d_ary_heap_new(AvTracer *t, int d, int capacity, const int *values, int n) {
  // The values followed by zeros, one slot for each unit of capacity.
  int *padded = AV_NEW(int, capacity);
  for (int i = 0; i < n && i < capacity; i++) padded[i] = values[i];
  DAryHeap heap = {t, d, capacity, n, NULL, NULL, {0}};
  heap.items = av_array(t, "items", padded, capacity);
  heap.tree = av_nodes(t, "tree", "tree");
  av_array_extent(heap.items, heap.size, heap.capacity);
  av_array_range(heap.items, "heap", 0, heap.size - 1);
  for (int i = 0; i < heap.size; i++) {
    grow(&heap, i);
  }
  show_size(&heap);
  if (heap.size > 1) {
    heapify(&heap);
  }
  return heap;
}

// Add a value in the next free slot and let it rise. Refused when the heap is full.
static bool insert(DAryHeap *heap, int value) {
  if (heap->size == heap->capacity) {
    av_note(heap->t, "The heap is full: insert refused");
    return false;
  }
  av_array_set(heap->items, heap->size, value);
  grow(heap, heap->size);
  heap->size++;
  av_array_range(heap->items, "heap", 0, heap->size - 1);
  show_size(heap);
  sift_up(heap, heap->size - 1);
  return true;
}

// Remove the smallest value into *out; false if the heap is empty.
static bool extract_min(DAryHeap *heap, int *out) {
  if (heap->size == 0) {
    av_note(heap->t, "The heap is empty: extract_min refused");
    return false;
  }
  int smallest = av_array_get(heap->items, 0);
  av_set(heap->t, "extracted", av_int(smallest));
  int last = heap->size - 1;
  if (last > 0) {
    exchange(heap, 0, last);  // the last leaf takes the root's place
  }
  heap->size--;
  av_array_extent(heap->items, heap->size, heap->capacity);
  av_array_range(heap->items, "heap", 0, heap->size - 1);
  shrink(heap, last);
  show_size(heap);
  sift_down(heap, 0);
  *out = smallest;
  return true;
}

static void run(const AvJson *input, AvTracer *t) {
  int d = (int)av_get_int(input, "d");
  av_set(t, "d", av_int(d));
  const AvJson *values = av_get(input, "values");
  DAryHeap heap = d_ary_heap_new(t, d, (int)av_get_int(input, "capacity"), av_as_ints(values), av_len(values));
  const AvJson *operations = av_get(input, "operations");
  int value;
  for (int k = 0; k < av_len(operations); k++) {
    const AvJson *operation = av_at(operations, k);
    const char *name = av_at_str(operation, 0);
    if (strcmp(name, "insert") == 0) {
      insert(&heap, (int)av_at_int(operation, 1));
    } else if (strcmp(name, "extract_min") == 0) {
      extract_min(&heap, &value);
    }
  }
}

ALGOVIZ_TOPIC("trees/d-ary-heap", run);
