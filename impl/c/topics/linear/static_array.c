// A static array: a block of slots of fixed capacity, of which the first `size` hold values.
#include "algoviz/topic.h"

typedef struct {
  AvTracer *t;
  AvArray *items;
  int size;
} StaticArray;

static StaticArray static_array(AvTracer *t, int capacity, const int *values, int n) {
  // The values followed by zeros, one entry per slot.
  int *padded = AV_NEW(int, capacity);
  for (int i = 0; i < n && i < capacity; i++) padded[i] = values[i];
  StaticArray array = {t, av_array(t, "items", padded, capacity), n};
  av_array_range(array.items, "in use", 0, array.size - 1);
  av_set(t, "size", av_int(array.size));
  return array;
}

// Return the value at an index, or nothing if no value is there. One step, wherever it is.
static bool get(StaticArray *array, int index, int *out) {
  if (index < 0 || index >= array->size) {
    av_notef(array->t, "Index %d is out of range: get refused", index);
    return false;
  }
  *out = av_array_get(array->items, index);
  return true;
}

// Insert a value at an index. Every value from there on moves one slot right.
static bool insert(StaticArray *array, int index, int value) {
  if (array->size == av_array_size(array->items)) {
    av_note(array->t, "The array is full: insert refused");
    return false;
  }
  if (index < 0 || index > array->size) {
    av_notef(array->t, "Index %d is out of range: insert refused", index);
    return false;
  }
  av_array_pointer(array->items, "index", index);
  for (int i = array->size; i > index; --i) {  // from the right, so nothing is overwritten
    int moved = av_array_get(array->items, i - 1);
    av_array_set(array->items, i, moved);
  }
  av_array_set(array->items, index, value);
  ++array->size;
  av_array_range(array->items, "in use", 0, array->size - 1);
  av_set(array->t, "size", av_int(array->size));
  av_array_pointer(array->items, "index", -1);
  return true;
}

// Remove the value at an index and return it. Every value after it moves one slot left.
static bool remove_at(StaticArray *array, int index, int *out) {
  if (index < 0 || index >= array->size) {
    av_notef(array->t, "Index %d is out of range: remove refused", index);
    return false;
  }
  av_array_pointer(array->items, "index", index);
  int removed = av_array_get(array->items, index);
  for (int i = index; i < array->size - 1; ++i) {
    int moved = av_array_get(array->items, i + 1);
    av_array_set(array->items, i, moved);
  }
  --array->size;  // the last slot keeps its old value, but it is no longer in use
  av_array_range(array->items, "in use", 0, array->size - 1);
  av_set(array->t, "size", av_int(array->size));
  av_array_pointer(array->items, "index", -1);
  *out = removed;
  return true;
}

static void apply(StaticArray *array, const AvJson *operation) {
  const char *name = av_at_str(operation, 0);
  int value;
  if (strcmp(name, "get") == 0) {
    get(array, (int)av_at_int(operation, 1), &value);
  } else if (strcmp(name, "insert") == 0) {
    insert(array, (int)av_at_int(operation, 1), (int)av_at_int(operation, 2));
  } else if (strcmp(name, "remove") == 0) {
    remove_at(array, (int)av_at_int(operation, 1), &value);
  }
}

static void run(const AvJson *input, AvTracer *t) {
  const AvJson *values = av_get(input, "values");
  StaticArray array = static_array(t, (int)av_get_int(input, "capacity"), av_as_ints(values), av_len(values));
  const AvJson *operations = av_get(input, "operations");
  for (int k = 0; k < av_len(operations); k++) {
    apply(&array, av_at(operations, k));
  }
}

ALGOVIZ_TOPIC("linear/static-array", run);
