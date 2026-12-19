// A binary min-heap: a complete binary tree in an array, with the smallest value at the root.
#include "algoviz/topic.h"

// A min-heap of integers with a fixed capacity. The children of items[i] are items[2i+1] and items[2i+2].
typedef struct {
  AvTracer *t;
  int capacity;
  int size;
  AvArray *items;
} BinaryHeap;

// Let items[i] rise while it is smaller than its parent, items[(i-1)/2].
static void sift_up(BinaryHeap *heap, int i) {
  while (i > 0) {
    int parent = (i - 1) / 2;
    if (!av_array_less(heap->items, i, parent)) {
      break;
    }
    av_array_swap(heap->items, i, parent);
    i = parent;
  }
}

// Let items[i] sink until neither child is smaller.
static void sift_down(BinaryHeap *heap, int i) {
  while (2 * i + 1 < heap->size) {
    int child = 2 * i + 1;
    if (child + 1 < heap->size && av_array_less(heap->items, child + 1, child)) {
      ++child;  // the smaller of the two children
    }
    if (!av_array_less(heap->items, child, i)) {
      break;
    }
    av_array_swap(heap->items, i, child);
    i = child;
  }
}

// Floyd's construction: sift down every parent, from the last one back to the root.
static void heapify(BinaryHeap *heap) {
  av_note(heap->t, "Heapify: sift down every parent, from the last one back to the root");
  for (int i = heap->size / 2 - 1; i >= 0; --i) {
    sift_down(heap, i);
  }
}

// Start with the given values, in any order, and arrange them as a heap.
static BinaryHeap binary_heap_new(AvTracer *t, int capacity, const int *values, int n) {
  // The values followed by zeros, one slot for each unit of capacity.
  int *padded = AV_NEW(int, capacity);
  for (int i = 0; i < n && i < capacity; i++) padded[i] = values[i];
  BinaryHeap heap = {t, capacity, n, av_heap_array(t, "items", padded, capacity)};
  av_array_range(heap.items, "heap", 0, heap.size - 1);
  av_set(t, "size", av_int(heap.size));
  if (heap.size > 1) {
    heapify(&heap);
  }
  return heap;
}

// Add a value in the next free slot and let it rise. Refused when the heap is full.
static bool insert(BinaryHeap *heap, int value) {
  if (heap->size == heap->capacity) {
    av_note(heap->t, "The heap is full: insert refused");
    return false;
  }
  av_array_set(heap->items, heap->size, value);
  ++heap->size;
  av_array_range(heap->items, "heap", 0, heap->size - 1);
  av_set(heap->t, "size", av_int(heap->size));
  sift_up(heap, heap->size - 1);
  return true;
}

// The smallest value, which stays in the heap; false if the heap is empty.
static bool peek(BinaryHeap *heap, int *out) {
  if (heap->size == 0) {
    av_note(heap->t, "The heap is empty: nothing to peek at");
    return false;
  }
  *out = av_array_get(heap->items, 0);
  return true;
}

// Remove the smallest value into *out; false if the heap is empty.
static bool extract_min(BinaryHeap *heap, int *out) {
  if (heap->size == 0) {
    av_note(heap->t, "The heap is empty: extract_min refused");
    return false;
  }
  int smallest = av_array_get(heap->items, 0);
  av_set(heap->t, "extracted", av_int(smallest));
  int last = heap->size - 1;
  if (last > 0) {
    av_array_swap(heap->items, 0, last);  // the last leaf takes the root's place
  }
  --heap->size;
  av_array_range(heap->items, "heap", 0, heap->size - 1);
  av_array_set(heap->items, last, 0);
  av_set(heap->t, "size", av_int(heap->size));
  sift_down(heap, 0);
  *out = smallest;
  return true;
}

static void apply(BinaryHeap *heap, const AvJson *operation) {
  const char *name = av_at_str(operation, 0);
  int value;
  if (strcmp(name, "insert") == 0) {
    insert(heap, (int)av_at_int(operation, 1));
  } else if (strcmp(name, "extract_min") == 0) {
    extract_min(heap, &value);
  } else if (strcmp(name, "peek") == 0) {
    peek(heap, &value);
  }
}

static void run(const AvJson *input, AvTracer *t) {
  const AvJson *values = av_get(input, "values");
  BinaryHeap heap = binary_heap_new(t, (int)av_get_int(input, "capacity"), av_as_ints(values), av_len(values));
  const AvJson *operations = av_get(input, "operations");
  for (int k = 0; k < av_len(operations); k++) {
    apply(&heap, av_at(operations, k));
  }
}

ALGOVIZ_TOPIC("trees/binary-heap", run);
