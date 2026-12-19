// A doubly linked list: nodes that each hold a value and links to both neighbours.
#include "algoviz/topic.h"

typedef struct {
  AvTracer *t;
  AvNodes *nodes;
  AvNode *head;
  AvNode *tail;
} DoublyLinkedList;

static void unlink_node(DoublyLinkedList *list, AvNode *node);

// Add a value at the head. Constant time.
static void push_front(DoublyLinkedList *list, int value) {
  AvNode *node = av_nodes_create(list->nodes, value);
  if (list->head == NULL) {
    list->tail = node;
    av_nodes_pointer(list->nodes, "tail", list->tail);
  } else {
    av_node_set_next(node, list->head);  // the new node's own link first
    av_node_set_prev(list->head, node);
  }
  list->head = node;
  av_nodes_pointer(list->nodes, "head", list->head);
}

// Add a value at the tail. Constant time.
static void push_back(DoublyLinkedList *list, int value) {
  AvNode *node = av_nodes_create(list->nodes, value);
  if (list->tail == NULL) {
    list->head = node;
    av_nodes_pointer(list->nodes, "head", list->head);
  } else {
    av_node_set_prev(node, list->tail);  // the new node's own link first
    av_node_set_next(list->tail, node);
  }
  list->tail = node;
  av_nodes_pointer(list->nodes, "tail", list->tail);
}

// Remove the head and store its value in *out; false if the list is empty. Constant time.
static bool pop_front(DoublyLinkedList *list, int *out) {
  AvNode *node = list->head;
  if (node == NULL) {
    av_note(list->t, "The list is empty: nothing to pop");
    return false;
  }
  int value = av_node_value(node);
  unlink_node(list, node);
  *out = value;
  return true;
}

// Remove the tail and store its value in *out; false if the list is empty. Constant time.
static bool pop_back(DoublyLinkedList *list, int *out) {
  AvNode *node = list->tail;
  if (node == NULL) {
    av_note(list->t, "The list is empty: nothing to pop");
    return false;
  }
  int value = av_node_value(node);
  unlink_node(list, node);
  *out = value;
  return true;
}

// Walk from the head to the first node holding the value. Leaves `cur` showing.
static AvNode *find(DoublyLinkedList *list, int value) {
  AvNode *cur = list->head;
  av_nodes_pointer(list->nodes, "cur", cur);
  while (cur != NULL && av_node_value(cur) != value) {
    cur = av_node_next(cur);
    av_nodes_pointer(list->nodes, "cur", cur);
  }
  return cur;
}

// Insert a value just after the first node holding `target`.
static bool insert_after(DoublyLinkedList *list, int target, int value) {
  AvNode *node = find(list, target);
  if (node != NULL) {
    AvNode *fresh = av_nodes_create(list->nodes, value);
    AvNode *after = av_node_next(node);
    av_node_set_prev(fresh, node);   // the new node's two links first:
    av_node_set_next(fresh, after);  // so far nothing in the list has changed
    av_node_set_next(node, fresh);
    if (after == NULL) {
      list->tail = fresh;
      av_nodes_pointer(list->nodes, "tail", list->tail);
    } else {
      av_node_set_prev(after, fresh);
    }
  }
  av_nodes_drop(list->nodes, "cur");
  return node != NULL;
}

// Unlink and release the first node holding the value.
static bool remove_value(DoublyLinkedList *list, int value) {
  AvNode *node = find(list, value);
  if (node != NULL) {
    unlink_node(list, node);
  }
  av_nodes_drop(list->nodes, "cur");
  return node != NULL;
}

// Take a node out of the list. It knows both neighbours, so nothing is searched for.
static void unlink_node(DoublyLinkedList *list, AvNode *node) {
  AvNode *before = av_node_prev(node);
  AvNode *after = av_node_next(node);
  if (before == NULL) {
    list->head = after;
    av_nodes_pointer(list->nodes, "head", list->head);
  } else {
    av_node_set_next(before, after);
  }
  if (after == NULL) {
    list->tail = before;
    av_nodes_pointer(list->nodes, "tail", list->tail);
  } else {
    av_node_set_prev(after, before);
  }
  av_nodes_free(list->nodes, node);
}

static void apply(DoublyLinkedList *items, const AvJson *operation) {
  const char *name = av_at_str(operation, 0);
  int value;
  if (strcmp(name, "push_front") == 0) {
    push_front(items, (int)av_at_int(operation, 1));
  } else if (strcmp(name, "push_back") == 0) {
    push_back(items, (int)av_at_int(operation, 1));
  } else if (strcmp(name, "pop_front") == 0) {
    pop_front(items, &value);
  } else if (strcmp(name, "pop_back") == 0) {
    pop_back(items, &value);
  } else if (strcmp(name, "insert_after") == 0) {
    insert_after(items, (int)av_at_int(operation, 1), (int)av_at_int(operation, 2));
  } else if (strcmp(name, "remove") == 0) {
    remove_value(items, (int)av_at_int(operation, 1));
  }
}

static void run(const AvJson *input, AvTracer *t) {
  DoublyLinkedList items = {t, av_nodes(t, "list", "list"), NULL, NULL};
  const AvJson *operations = av_get(input, "operations");
  for (int k = 0; k < av_len(operations); k++) {
    apply(&items, av_at(operations, k));
  }
}

ALGOVIZ_TOPIC("linear/doubly-linked-list", run);
