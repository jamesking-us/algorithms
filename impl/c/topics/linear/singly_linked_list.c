// A singly linked list: nodes that each hold a value and a link to the next node.
#include "algoviz/topic.h"

typedef struct {
  AvNodes *nodes;
  AvNode *head;
  AvNode *tail;
} SinglyLinkedList;

// Add a value at the head. Constant time.
static void push_front(SinglyLinkedList *list, int value) {
  AvNode *node = av_nodes_create(list->nodes, value);
  av_node_set_next(node, list->head);
  list->head = node;
  av_nodes_pointer(list->nodes, "head", list->head);
  if (list->tail == NULL) {
    list->tail = node;
    av_nodes_pointer(list->nodes, "tail", list->tail);
  }
}

// Add a value at the tail. Constant time, because the list remembers its tail.
static void push_back(SinglyLinkedList *list, int value) {
  AvNode *node = av_nodes_create(list->nodes, value);
  if (list->tail == NULL) {
    list->head = node;
    av_nodes_pointer(list->nodes, "head", list->head);
  } else {
    av_node_set_next(list->tail, node);
  }
  list->tail = node;
  av_nodes_pointer(list->nodes, "tail", list->tail);
}

// Return the first node holding the value, or NULL. Walks from the head.
static AvNode *find(SinglyLinkedList *list, int value) {
  AvNode *cur = list->head;
  av_nodes_pointer(list->nodes, "cur", cur);
  while (cur != NULL && av_node_value(cur) != value) {
    cur = av_node_next(cur);
    av_nodes_pointer(list->nodes, "cur", cur);
  }
  av_nodes_drop(list->nodes, "cur");
  return cur;
}

// Insert a value just after the first node holding `target`.
static bool insert_after(SinglyLinkedList *list, int target, int value) {
  AvNode *node = find(list, target);
  if (node == NULL) {
    return false;
  }
  AvNode *fresh = av_nodes_create(list->nodes, value);
  av_node_set_next(fresh, av_node_next(node));  // first, so the rest of the list is never lost
  av_node_set_next(node, fresh);
  if (list->tail == node) {
    list->tail = fresh;
    av_nodes_pointer(list->nodes, "tail", list->tail);
  }
  return true;
}

// Unlink and release the first node holding the value.
static bool remove_value(SinglyLinkedList *list, int value) {
  AvNode *prev = NULL;
  AvNode *cur = list->head;
  av_nodes_pointer(list->nodes, "cur", cur);
  while (cur != NULL && av_node_value(cur) != value) {
    prev = cur;
    cur = av_node_next(cur);
    av_nodes_pointer(list->nodes, "prev", prev);
    av_nodes_pointer(list->nodes, "cur", cur);
  }
  if (cur != NULL) {
    if (prev == NULL) {
      list->head = av_node_next(cur);
      av_nodes_pointer(list->nodes, "head", list->head);
    } else {
      av_node_set_next(prev, av_node_next(cur));
    }
    if (list->tail == cur) {
      list->tail = prev;
      av_nodes_pointer(list->nodes, "tail", list->tail);
    }
    av_nodes_free(list->nodes, cur);
  }
  av_nodes_drop(list->nodes, "prev");
  av_nodes_drop(list->nodes, "cur");
  return cur != NULL;
}

// Reverse the list in place by turning every link around.
static void reverse(SinglyLinkedList *list) {
  AvNode *prev = NULL;
  AvNode *cur = list->head;
  list->tail = list->head;
  av_nodes_pointer(list->nodes, "tail", list->tail);
  while (cur != NULL) {
    av_nodes_pointer(list->nodes, "prev", prev);
    av_nodes_pointer(list->nodes, "cur", cur);
    AvNode *following = av_node_next(cur);
    av_node_set_next(cur, prev);
    prev = cur;
    cur = following;
  }
  list->head = prev;
  av_nodes_pointer(list->nodes, "head", list->head);
  av_nodes_drop(list->nodes, "prev");
  av_nodes_drop(list->nodes, "cur");
}

static void apply(SinglyLinkedList *items, const AvJson *operation) {
  const char *name = av_at_str(operation, 0);
  if (strcmp(name, "push_front") == 0) {
    push_front(items, (int)av_at_int(operation, 1));
  } else if (strcmp(name, "push_back") == 0) {
    push_back(items, (int)av_at_int(operation, 1));
  } else if (strcmp(name, "find") == 0) {
    find(items, (int)av_at_int(operation, 1));
  } else if (strcmp(name, "insert_after") == 0) {
    insert_after(items, (int)av_at_int(operation, 1), (int)av_at_int(operation, 2));
  } else if (strcmp(name, "remove") == 0) {
    remove_value(items, (int)av_at_int(operation, 1));
  } else if (strcmp(name, "reverse") == 0) {
    reverse(items);
  }
}

static void run(const AvJson *input, AvTracer *t) {
  SinglyLinkedList items = {av_nodes(t, "list", "list"), NULL, NULL};
  const AvJson *operations = av_get(input, "operations");
  for (int k = 0; k < av_len(operations); k++) {
    apply(&items, av_at(operations, k));
  }
}

ALGOVIZ_TOPIC("linear/singly-linked-list", run);
