// A priority queue: items wait with a priority, and the one whose priority comes first is the next out.
#include "algoviz/topic.h"

// An item and the priority it waits with.
typedef struct {
  int item;
  int priority;
} Entry;

// Items, numbered from 0, each waiting with a priority, on a binary heap of fixed capacity.
//
// Slot i of the heap holds priority[i] and, beside it, the item it belongs to, item_at[i].
// position[item] is the slot an item is in, or -1: it is what lets change_priority find an item.
typedef struct {
  AvTracer *t;
  int capacity;
  bool highest_first;
  int size;
  AvArray *priority;
  int *item_at;
  AvArray *position;
} PriorityQueue;

// An empty queue for items 0..item_limit-1. The highest priority is served first, or the lowest.
static PriorityQueue priority_queue_new(AvTracer *t, int capacity, bool highest_first, int item_limit) {
  PriorityQueue queue = {t, capacity, highest_first, 0, NULL, NULL, NULL};
  queue.priority = av_heap_array(t, "priority", AV_NEW(int, capacity), capacity);
  queue.item_at = AV_NEW(int, capacity);
  int *positions = AV_NEW(int, item_limit);
  for (int i = 0; i < item_limit; i++) positions[i] = -1;
  queue.position = av_array(t, "position", positions, item_limit);
  av_array_range(queue.priority, "heap", 0, -1);
  av_set(t, "size", av_int(queue.size));
  return queue;
}

static const char *describe(Entry entry) { return av_format("item %d, priority %d", entry.item, entry.priority); }

// Is the priority in slot i served before the one in slot j?
static bool before(PriorityQueue *queue, int i, int j) {
  if (queue->highest_first) {
    return av_array_less(queue->priority, j, i);
  }
  return av_array_less(queue->priority, i, j);
}

// Exchange two slots: the priorities, the items beside them, and the items' recorded positions.
static void swap(PriorityQueue *queue, int i, int j) {
  av_array_swap(queue->priority, i, j);
  int item = queue->item_at[i];
  queue->item_at[i] = queue->item_at[j];
  queue->item_at[j] = item;
  av_array_set(queue->position, queue->item_at[i], i);
  av_array_set(queue->position, queue->item_at[j], j);
}

// Let slot i rise while it is served before its parent.
static void sift_up(PriorityQueue *queue, int i) {
  while (i > 0) {
    int parent = (i - 1) / 2;
    if (!before(queue, i, parent)) {
      break;
    }
    swap(queue, i, parent);
    i = parent;
  }
}

// Let slot i sink until neither child is served before it.
static void sift_down(PriorityQueue *queue, int i) {
  while (2 * i + 1 < queue->size) {
    int child = 2 * i + 1;
    if (child + 1 < queue->size && before(queue, child + 1, child)) {
      ++child;  // the child that is served first
    }
    if (!before(queue, child, i)) {
      break;
    }
    swap(queue, i, child);
    i = child;
  }
}

// Add an item that is not in the queue. Refused when the queue is full.
static bool push(PriorityQueue *queue, int item, int priority) {
  if (queue->size == queue->capacity) {
    av_note(queue->t, "The queue is full: push refused");
    return false;
  }
  int slot = queue->size;
  av_array_set(queue->priority, slot, priority);
  queue->item_at[slot] = item;
  av_array_set(queue->position, item, slot);
  ++queue->size;
  av_array_range(queue->priority, "heap", 0, queue->size - 1);
  av_set(queue->t, "size", av_int(queue->size));
  sift_up(queue, slot);
  return true;
}

// The item that would be served next and its priority; false if the queue is empty.
static bool peek(PriorityQueue *queue, Entry *out) {
  if (queue->size == 0) {
    av_note(queue->t, "The queue is empty: nothing to peek at");
    return false;
  }
  Entry first = {queue->item_at[0], av_array_get(queue->priority, 0)};
  av_set(queue->t, "first", av_str(describe(first)));
  *out = first;
  return true;
}

// Remove the item that is served next and its priority; false if the queue is empty.
static bool pop(PriorityQueue *queue, Entry *out) {
  if (queue->size == 0) {
    av_note(queue->t, "The queue is empty: pop refused");
    return false;
  }
  Entry first = {queue->item_at[0], av_array_get(queue->priority, 0)};
  av_set(queue->t, "popped", av_str(describe(first)));
  int last = queue->size - 1;
  if (last > 0) {
    swap(queue, 0, last);  // the last leaf takes the root's place
  }
  --queue->size;
  av_array_range(queue->priority, "heap", 0, queue->size - 1);
  av_array_set(queue->priority, last, 0);
  av_array_set(queue->position, first.item, -1);
  av_set(queue->t, "size", av_int(queue->size));
  sift_down(queue, 0);
  *out = first;
  return true;
}

// Give a waiting item a new priority and move it to where it now belongs.
static bool change_priority(PriorityQueue *queue, int item, int priority) {
  int slot = 0 <= item && item < av_array_size(queue->position) ? av_array_get(queue->position, item) : -1;
  if (slot == -1) {
    av_notef(queue->t, "Item %d is not in the queue: nothing changes", item);
    return false;
  }
  int old = av_array_get(queue->priority, slot);
  av_array_set(queue->priority, slot, priority);
  if ((priority > old) == queue->highest_first) {
    sift_up(queue, slot);  // it is now served sooner than before
  } else {
    sift_down(queue, slot);
  }
  return true;
}

// Merge sorted lists into one: keep the head of every list in a queue and always take the smallest.
static void merge_sorted(const AvJson *lists, AvTracer *t) {
  int count = av_len(lists);
  int *starts = AV_NEW(int, count);  // where each list begins in the row that shows them end to end
  AvInts row = {0};
  for (int k = 0; k < count; ++k) {
    starts[k] = row.len;
    for (int i = 0; i < av_len(av_at(lists, k)); i++) av_push(&row, (int)av_at_int(av_at(lists, k), i));
  }
  AvArray *source = av_array(t, "lists", row.items, row.len);
  for (int k = 0; k < count; ++k) {
    int length = av_len(av_at(lists, k));
    if (length > 0) {
      av_array_range(source, av_format("list %d", k), starts[k], starts[k] + length - 1);
    }
  }
  PriorityQueue queue = priority_queue_new(t, count, false, count);
  AvList *merged = av_list(t, "merged", NULL);
  int *taken = AV_NEW(int, count);  // how many values have been taken from each list
  for (int k = 0; k < count; ++k) {
    if (av_len(av_at(lists, k)) > 0) {
      int head = av_array_get(source, starts[k]);
      av_array_mark(source, starts[k], "active");
      push(&queue, k, head);
    }
  }
  while (queue.size > 0) {
    Entry smallest;
    pop(&queue, &smallest);
    int k = smallest.item;
    int at = starts[k] + taken[k];  // where the value just taken sits in the row
    av_array_mark(source, at, "path");
    av_list_append(merged, smallest.priority);
    ++taken[k];
    if (taken[k] < av_len(av_at(lists, k))) {
      int head = av_array_get(source, at + 1);  // the next head of the same list
      av_array_mark(source, at + 1, "active");
      push(&queue, k, head);
    }
  }
}

static void run(const AvJson *input, AvTracer *t) {
  if (av_has(input, "lists")) {
    merge_sorted(av_get(input, "lists"), t);
    return;
  }
  const AvJson *operations = av_get(input, "operations");
  int pushes = 0;
  for (int k = 0; k < av_len(operations); k++) {
    if (strcmp(av_at_str(av_at(operations, k), 0), "push") == 0) {
      ++pushes;
    }
  }
  PriorityQueue queue = priority_queue_new(t, (int)av_get_int(input, "capacity"),
                                           strcmp(av_get_str(input, "first"), "highest") == 0, pushes);
  int next_item = 0;  // each push gets the next item number, like a ticket
  Entry entry;
  for (int k = 0; k < av_len(operations); k++) {
    const AvJson *operation = av_at(operations, k);
    const char *name = av_at_str(operation, 0);
    if (strcmp(name, "push") == 0) {
      push(&queue, next_item, (int)av_at_int(operation, 1));
      ++next_item;
    } else if (strcmp(name, "pop") == 0) {
      pop(&queue, &entry);
    } else if (strcmp(name, "peek") == 0) {
      peek(&queue, &entry);
    } else if (strcmp(name, "change_priority") == 0) {
      change_priority(&queue, (int)av_at_int(operation, 1), (int)av_at_int(operation, 2));
    }
  }
}

ALGOVIZ_TOPIC("trees/priority-queue", run);
