// A queue: first in, first out. Built on singly linked nodes, it never fills up.
#include "algoviz/topic.h"

typedef struct {
  AvTracer *t;
  AvNodes *nodes;
  AvNode *front;  // the oldest value: the next to leave
  AvNode *back;   // the newest value
} Queue;

// Add a value at the back. Constant time.
static void enqueue(Queue *queue, int value) {
  AvNode *node = av_nodes_create(queue->nodes, value);
  if (queue->back == NULL) {
    queue->front = node;
    av_nodes_pointer(queue->nodes, "front", queue->front);
  } else {
    av_node_set_next(queue->back, node);
  }
  queue->back = node;
  av_nodes_pointer(queue->nodes, "back", queue->back);
}

// Remove the value at the front and store it in *out; false if the queue is empty.
static bool dequeue(Queue *queue, int *out) {
  AvNode *node = queue->front;
  if (node == NULL) {
    av_note(queue->t, "The queue is empty: dequeue refused");
    return false;
  }
  int value = av_node_value(node);
  queue->front = av_node_next(node);
  av_nodes_pointer(queue->nodes, "front", queue->front);
  if (queue->front == NULL) {
    queue->back = NULL;
    av_nodes_pointer(queue->nodes, "back", queue->back);
  }
  av_nodes_free(queue->nodes, node);
  *out = value;
  return true;
}

// Store the value at the front in *out without removing it; false if the queue is empty.
static bool peek(Queue *queue, int *out) {
  if (queue->front == NULL) {
    av_note(queue->t, "The queue is empty: nothing to peek at");
    return false;
  }
  *out = av_node_value(queue->front);
  return true;
}

static void apply(Queue *queue, const AvJson *operation) {
  const char *name = av_at_str(operation, 0);
  int value;
  if (strcmp(name, "enqueue") == 0) {
    enqueue(queue, (int)av_at_int(operation, 1));
  } else if (strcmp(name, "dequeue") == 0) {
    dequeue(queue, &value);
  } else if (strcmp(name, "peek") == 0) {
    peek(queue, &value);
  }
}

static void run(const AvJson *input, AvTracer *t) {
  Queue queue = {t, av_nodes(t, "list", "list"), NULL, NULL};
  const AvJson *operations = av_get(input, "operations");
  for (int k = 0; k < av_len(operations); k++) {
    apply(&queue, av_at(operations, k));
  }
}

ALGOVIZ_TOPIC("linear/queue", run);
