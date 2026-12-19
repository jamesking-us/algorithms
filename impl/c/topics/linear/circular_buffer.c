// A circular buffer: a queue in a fixed array whose two ends wrap around to the start.
#include "algoviz/topic.h"

typedef struct {
  AvTracer *t;
  int capacity;
  AvArray *items;
  int head;  // index of the oldest value: the next to leave
  int tail;  // index of the slot the next value goes into
  int count;
} CircularBuffer;

static CircularBuffer circular_buffer(AvTracer *t, int capacity) {
  CircularBuffer buffer = {t, capacity, av_array(t, "items", AV_NEW(int, capacity), capacity), 0, 0, 0};
  av_array_pointer(buffer.items, "head", buffer.head);
  av_array_pointer(buffer.items, "tail", buffer.tail);
  av_set(t, "count", av_int(buffer.count));
  return buffer;
}

// Store a value at the tail. Refused when every slot is in use.
static bool enqueue(CircularBuffer *buffer, int value) {
  if (buffer->count == buffer->capacity) {
    av_note(buffer->t, "The buffer is full: enqueue refused");
    return false;
  }
  av_array_set(buffer->items, buffer->tail, value);
  av_array_mark(buffer->items, buffer->tail, "active");
  buffer->tail = (buffer->tail + 1) % buffer->capacity;  // past the last slot comes slot 0
  av_array_pointer(buffer->items, "tail", buffer->tail);
  ++buffer->count;
  av_set(buffer->t, "count", av_int(buffer->count));
  return true;
}

// Take the oldest value from the head and store it in *out; false if the buffer is empty.
static bool dequeue(CircularBuffer *buffer, int *out) {
  if (buffer->count == 0) {
    av_note(buffer->t, "The buffer is empty: dequeue refused");
    return false;
  }
  int value = av_array_get(buffer->items, buffer->head);
  av_array_mark(buffer->items, buffer->head, "idle");
  buffer->head = (buffer->head + 1) % buffer->capacity;
  av_array_pointer(buffer->items, "head", buffer->head);
  --buffer->count;
  av_set(buffer->t, "count", av_int(buffer->count));
  *out = value;
  return true;
}

static void apply(CircularBuffer *buffer, const AvJson *operation) {
  const char *name = av_at_str(operation, 0);
  int value;
  if (strcmp(name, "enqueue") == 0) {
    enqueue(buffer, (int)av_at_int(operation, 1));
  } else if (strcmp(name, "dequeue") == 0) {
    dequeue(buffer, &value);
  }
}

static void run(const AvJson *input, AvTracer *t) {
  CircularBuffer buffer = circular_buffer(t, (int)av_get_int(input, "capacity"));
  const AvJson *operations = av_get(input, "operations");
  for (int k = 0; k < av_len(operations); k++) {
    apply(&buffer, av_at(operations, k));
  }
}

ALGOVIZ_TOPIC("linear/circular-buffer", run);
