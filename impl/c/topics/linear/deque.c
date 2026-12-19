// A deque (double-ended queue): values go in and out at both ends of a circular array.
#include "algoviz/topic.h"

typedef struct {
  AvTracer *t;
  int capacity;
  AvArray *items;
  int front;  // index of the first value
  int back;   // index of the slot just past the last value
  int count;
} Deque;

static Deque deque_new(AvTracer *t, int capacity) {
  Deque deque = {t, capacity, av_array(t, "items", AV_NEW(int, capacity), capacity), 0, 0, 0};
  av_array_pointer(deque.items, "front", deque.front);
  av_array_pointer(deque.items, "back", deque.back);
  av_set(t, "count", av_int(deque.count));
  return deque;
}

// Add a value at the back. Refused when every slot is in use.
static bool push_back(Deque *deque, int value) {
  if (deque->count == deque->capacity) {
    av_note(deque->t, "The deque is full: push refused");
    return false;
  }
  av_array_set(deque->items, deque->back, value);
  av_array_mark(deque->items, deque->back, "active");
  deque->back = (deque->back + 1) % deque->capacity;
  av_array_pointer(deque->items, "back", deque->back);
  ++deque->count;
  av_set(deque->t, "count", av_int(deque->count));
  return true;
}

// Add a value at the front. Refused when every slot is in use.
static bool push_front(Deque *deque, int value) {
  if (deque->count == deque->capacity) {
    av_note(deque->t, "The deque is full: push refused");
    return false;
  }
  deque->front = (deque->front - 1 + deque->capacity) % deque->capacity;  // before slot 0 comes the last slot
  av_array_pointer(deque->items, "front", deque->front);
  av_array_set(deque->items, deque->front, value);
  av_array_mark(deque->items, deque->front, "active");
  ++deque->count;
  av_set(deque->t, "count", av_int(deque->count));
  return true;
}

// Remove the first value and store it in *out; false if the deque is empty.
static bool pop_front(Deque *deque, int *out) {
  if (deque->count == 0) {
    av_note(deque->t, "The deque is empty: pop refused");
    return false;
  }
  int value = av_array_get(deque->items, deque->front);
  av_array_mark(deque->items, deque->front, "idle");
  deque->front = (deque->front + 1) % deque->capacity;
  av_array_pointer(deque->items, "front", deque->front);
  --deque->count;
  av_set(deque->t, "count", av_int(deque->count));
  *out = value;
  return true;
}

// Remove the last value and store it in *out; false if the deque is empty.
static bool pop_back(Deque *deque, int *out) {
  if (deque->count == 0) {
    av_note(deque->t, "The deque is empty: pop refused");
    return false;
  }
  deque->back = (deque->back - 1 + deque->capacity) % deque->capacity;
  av_array_pointer(deque->items, "back", deque->back);
  int value = av_array_get(deque->items, deque->back);
  av_array_mark(deque->items, deque->back, "idle");
  --deque->count;
  av_set(deque->t, "count", av_int(deque->count));
  *out = value;
  return true;
}

static void apply(Deque *deque, const AvJson *operation) {
  const char *name = av_at_str(operation, 0);
  int value;
  if (strcmp(name, "push_front") == 0) {
    push_front(deque, (int)av_at_int(operation, 1));
  } else if (strcmp(name, "push_back") == 0) {
    push_back(deque, (int)av_at_int(operation, 1));
  } else if (strcmp(name, "pop_front") == 0) {
    pop_front(deque, &value);
  } else if (strcmp(name, "pop_back") == 0) {
    pop_back(deque, &value);
  }
}

static void run(const AvJson *input, AvTracer *t) {
  Deque deque = deque_new(t, (int)av_get_int(input, "capacity"));
  const AvJson *operations = av_get(input, "operations");
  for (int k = 0; k < av_len(operations); k++) {
    apply(&deque, av_at(operations, k));
  }
}

ALGOVIZ_TOPIC("linear/deque", run);
