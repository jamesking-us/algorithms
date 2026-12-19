// A min-max heap: a binary heap whose levels alternate between min and max, so that both the smallest and the largest value are at hand.
#include "algoviz/topic.h"

// Whether items[i] is on a min level: the root's level, then every second level below it.
static bool is_min_level(int i) {
  int level = 0;
  while (i > 0) {
    i = (i - 1) / 2;
    ++level;
  }
  return level % 2 == 0;
}

// A min-max heap of integers with a fixed capacity, stored as a binary heap is.
//
// Every value on a min level (depth 0, 2, 4...) is the smallest in its subtree; every value
// on a max level (depth 1, 3, 5...) is the largest in its subtree. So the smallest value is
// the root and the largest is one of the root's two children.
typedef struct {
  AvTracer *t;
  int capacity;
  int size;
  AvArray *items;
} MinMaxHeap;

static MinMaxHeap min_max_heap_new(AvTracer *t, int capacity) {
  MinMaxHeap heap = {t, capacity, 0, av_heap_array(t, "items", AV_NEW(int, capacity), capacity)};
  av_array_range(heap.items, "heap", 0, -1);
  av_set(t, "size", av_int(0));
  return heap;
}

// Rise two levels at a time while smaller than the grandparent.
static void push_up_min(MinMaxHeap *heap, int i) {
  while (i > 2) {
    int grandparent = ((i - 1) / 2 - 1) / 2;
    if (!av_array_less(heap->items, i, grandparent)) break;
    av_array_swap(heap->items, i, grandparent);
    i = grandparent;
  }
}

// Rise two levels at a time while larger than the grandparent.
static void push_up_max(MinMaxHeap *heap, int i) {
  while (i > 2) {
    int grandparent = ((i - 1) / 2 - 1) / 2;
    if (!av_array_less(heap->items, grandparent, i)) break;
    av_array_swap(heap->items, i, grandparent);
    i = grandparent;
  }
}

// Compare the new value with its parent once to learn which kind of level it belongs to, then climb by grandparents.
static void push_up(MinMaxHeap *heap, int i) {
  if (i == 0) return;
  int parent = (i - 1) / 2;
  if (is_min_level(i)) {
    if (av_array_less(heap->items, parent, i)) {
      av_note(heap->t, "Larger than its parent, a max node: swap, then climb the max levels by grandparents");
      av_array_swap(heap->items, i, parent);
      push_up_max(heap, parent);
    } else {
      av_note(heap->t, "Not larger than its parent, a max node: climb the min levels by grandparents");
      push_up_min(heap, i);
    }
  } else {
    if (av_array_less(heap->items, i, parent)) {
      av_note(heap->t, "Smaller than its parent, a min node: swap, then climb the min levels by grandparents");
      av_array_swap(heap->items, i, parent);
      push_up_min(heap, parent);
    } else {
      av_note(heap->t, "Not smaller than its parent, a min node: climb the max levels by grandparents");
      push_up_max(heap, i);
    }
  }
}

// The index of the smallest (or largest) of the children and grandchildren of items[i].
static int extreme_below(MinMaxHeap *heap, int i, bool smallest) {
  int first_child = 2 * i + 1;
  const int candidates[] = {first_child + 1, 2 * first_child + 1, 2 * first_child + 2, 2 * first_child + 3,
                            2 * first_child + 4};
  int best = first_child;
  for (int k = 0; k < 5; k++) {
    int c = candidates[k];
    if (c >= heap->size) break;
    if (smallest ? av_array_less(heap->items, c, best) : av_array_less(heap->items, best, c)) {
      best = c;
    }
  }
  return best;
}

// Sink on the min levels: swap with the smallest child or grandchild while it is smaller.
static void push_down_min(MinMaxHeap *heap, int i) {
  while (2 * i + 1 < heap->size) {
    int m = extreme_below(heap, i, true);
    if (m > 2 * i + 2) {  // a grandchild
      if (!av_array_less(heap->items, m, i)) break;
      av_array_swap(heap->items, m, i);
      int parent = (m - 1) / 2;
      if (av_array_less(heap->items, parent, m)) {  // it may now be larger than the max level between them
        av_array_swap(heap->items, m, parent);
      }
      i = m;
    } else {  // a child, on a max level: the value has no grandchildren to pass
      if (av_array_less(heap->items, m, i)) {
        av_array_swap(heap->items, m, i);
      }
      break;
    }
  }
}

// Sink on the max levels: swap with the largest child or grandchild while it is larger.
static void push_down_max(MinMaxHeap *heap, int i) {
  while (2 * i + 1 < heap->size) {
    int m = extreme_below(heap, i, false);
    if (m > 2 * i + 2) {  // a grandchild
      if (!av_array_less(heap->items, i, m)) break;
      av_array_swap(heap->items, m, i);
      int parent = (m - 1) / 2;
      if (av_array_less(heap->items, m, parent)) {  // it may now be smaller than the min level between them
        av_array_swap(heap->items, m, parent);
      }
      i = m;
    } else {  // a child, on a min level
      if (av_array_less(heap->items, i, m)) {
        av_array_swap(heap->items, m, i);
      }
      break;
    }
  }
}

static void push_down(MinMaxHeap *heap, int i) {
  if (is_min_level(i)) {
    push_down_min(heap, i);
  } else {
    push_down_max(heap, i);
  }
}

// Take items[at] out: the last leaf takes its place and sinks.
static int remove_at(MinMaxHeap *heap, int at, const char *which) {
  av_array_mark(heap->items, at, "target");
  int removed = av_array_get(heap->items, at);
  av_set(heap->t, which, av_int(removed));
  int last = heap->size - 1;
  if (at != last) {
    av_array_swap(heap->items, at, last);  // the last leaf takes the removed value's place
  }
  --heap->size;
  av_array_range(heap->items, "heap", 0, heap->size - 1);
  av_array_set(heap->items, last, 0);
  av_array_mark(heap->items, at, "idle");
  av_set(heap->t, "size", av_int(heap->size));
  if (at < heap->size) {
    push_down(heap, at);
  }
  return removed;
}

// Add a value in the next free slot and let it rise among the min or the max levels. Refused when full.
static bool insert(MinMaxHeap *heap, int value) {
  if (heap->size == heap->capacity) {
    av_note(heap->t, "The heap is full: insert refused");
    return false;
  }
  int i = heap->size;
  av_array_set(heap->items, i, value);
  ++heap->size;
  av_array_range(heap->items, "heap", 0, heap->size - 1);
  av_set(heap->t, "size", av_int(heap->size));
  push_up(heap, i);
  return true;
}

// Remove the smallest value, the root, into *out; false if the heap is empty.
static bool delete_min(MinMaxHeap *heap, int *out) {
  if (heap->size == 0) {
    av_note(heap->t, "The heap is empty: delete_min refused");
    return false;
  }
  av_note(heap->t, "The smallest value is the root");
  *out = remove_at(heap, 0, "min");
  return true;
}

// Remove the largest value, the larger child of the root, into *out; false if the heap is empty.
static bool delete_max(MinMaxHeap *heap, int *out) {
  if (heap->size == 0) {
    av_note(heap->t, "The heap is empty: delete_max refused");
    return false;
  }
  int at = 0;
  if (heap->size == 2) {
    at = 1;
  } else if (heap->size > 2) {
    at = av_array_less(heap->items, 1, 2) ? 2 : 1;
  }
  av_note(heap->t, at > 0 ? "The largest value is the larger child of the root" : "One value: it is the largest too");
  *out = remove_at(heap, at, "max");
  return true;
}

static void apply(MinMaxHeap *heap, const AvJson *operation) {
  const char *name = av_at_str(operation, 0);
  int value;
  if (strcmp(name, "insert") == 0) {
    insert(heap, (int)av_at_int(operation, 1));
  } else if (strcmp(name, "delete_min") == 0) {
    delete_min(heap, &value);
  } else if (strcmp(name, "delete_max") == 0) {
    delete_max(heap, &value);
  }
}

static void run(const AvJson *input, AvTracer *t) {
  MinMaxHeap heap = min_max_heap_new(t, (int)av_get_int(input, "capacity"));
  const AvJson *operations = av_get(input, "operations");
  for (int k = 0; k < av_len(operations); k++) {
    apply(&heap, av_at(operations, k));
  }
}

ALGOVIZ_TOPIC("trees/min-max-heap", run);
