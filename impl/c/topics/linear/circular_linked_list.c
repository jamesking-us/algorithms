// A circular linked list: the last node links back to the first, so the list has no end.
#include "algoviz/topic.h"

// A ring of nodes known by its tail. The head is the node after the tail, one step away.
typedef struct {
  AvNodes *nodes;
  AvNode *tail;
  int size;
} CircularLinkedList;

// Add a value before the head: the new node goes in after the tail.
static void push_front(CircularLinkedList *ring, int value) {
  AvNode *node = av_nodes_create(ring->nodes, value);
  if (ring->tail == NULL) {
    av_node_set_next(node, node);  // one node alone links to itself
    ring->tail = node;
    av_nodes_pointer(ring->nodes, "tail", ring->tail);
  } else {
    av_node_set_next(node, av_node_next(ring->tail));
    av_node_set_next(ring->tail, node);
  }
  ring->size++;
}

// Add a value after the tail: the same two links as push_front, and then the tail moves on to it.
static void push_back(CircularLinkedList *ring, int value) {
  push_front(ring, value);
  ring->tail = av_node_next(ring->tail);
  av_nodes_pointer(ring->nodes, "tail", ring->tail);
}

// Make the head the tail. Nothing is relinked: only the tail moves one step.
static void rotate(CircularLinkedList *ring) {
  if (ring->tail != NULL) {
    ring->tail = av_node_next(ring->tail);
    av_nodes_pointer(ring->nodes, "tail", ring->tail);
  }
}

// Unlink the node after `prev` and return its value.
static int remove_after(CircularLinkedList *ring, AvNode *prev) {
  AvNode *target = av_node_next(prev);
  int value = av_node_value(target);
  if (target == prev) {
    ring->tail = NULL;
    av_nodes_pointer(ring->nodes, "tail", NULL);
  } else {
    av_node_set_next(prev, av_node_next(target));
    if (target == ring->tail) {
      ring->tail = prev;
      av_nodes_pointer(ring->nodes, "tail", ring->tail);
    }
  }
  av_nodes_free(ring->nodes, target);
  ring->size--;
  return value;
}

// Remove the head and store its value in *out; false if the ring is empty.
static bool pop_front(CircularLinkedList *ring, int *out) {
  if (ring->tail == NULL) {
    return false;
  }
  *out = remove_after(ring, ring->tail);
  return true;
}

// Count round the ring and remove every `step`-th node until one is left. Stores the survivor's value in
// *survivor; false if the ring is empty.
static bool josephus(CircularLinkedList *ring, int step, AvList *out, int *survivor) {
  if (ring->tail == NULL) {
    return false;
  }
  AvNode *prev = ring->tail;
  while (ring->size > 1) {
    for (int count = 0; count < step - 1; count++) {
      prev = av_node_next(prev);
      av_nodes_pointer(ring->nodes, "prev", prev);
    }
    int removed = remove_after(ring, prev);
    av_list_append(out, removed);
  }
  av_nodes_drop(ring->nodes, "prev");
  *survivor = av_node_value(ring->tail);
  return true;
}

static void run(const AvJson *input, AvTracer *t) {
  CircularLinkedList ring = {av_nodes(t, "ring", "list"), NULL, 0};
  const AvJson *values = av_get(input, "values");
  for (int k = 0; k < av_len(values); k++) {
    push_back(&ring, (int)av_at_int(values, k));
  }
  AvList *out = NULL;
  const AvJson *operations = av_get(input, "operations");
  for (int k = 0; k < av_len(operations); k++) {
    const AvJson *operation = av_at(operations, k);
    const char *name = av_at_str(operation, 0);
    int value;
    if (strcmp(name, "push_front") == 0) {
      push_front(&ring, (int)av_at_int(operation, 1));
    } else if (strcmp(name, "push_back") == 0) {
      push_back(&ring, (int)av_at_int(operation, 1));
    } else if (strcmp(name, "rotate") == 0) {
      rotate(&ring);
    } else if (strcmp(name, "pop_front") == 0) {
      pop_front(&ring, &value);
    } else if (strcmp(name, "josephus") == 0) {
      if (out == NULL) {
        out = av_list(t, "removed", NULL);
      }
      int survivor;
      if (josephus(&ring, (int)av_at_int(operation, 1), out, &survivor)) {
        av_set(t, "survivor", av_int(survivor));
      }
    }
  }
}

ALGOVIZ_TOPIC("linear/circular-linked-list", run);
