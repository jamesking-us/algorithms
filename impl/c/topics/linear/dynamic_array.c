// Dynamic array: an array that grows by moving into a larger block when its block is full.
#include "algoviz/topic.h"

// Values in one contiguous block of memory, with spare slots at the end for values still to come.
typedef struct {
  AvTracer *t;
  AvArray *blocks[2];
  int current;
  int size;
  int capacity;
  int factor;     // multiplies the capacity when the block is full; 0 adds `add` slots instead
  int add;
  int shrink_at;  // halves the block when only one slot in that many is used; 0 never shrinks
  int copies;
} DynamicArray;

static DynamicArray dynamic_array(AvTracer *t, int capacity, int factor, int add, int shrink_at, int largest) {
  DynamicArray array = {t, {NULL, NULL}, 0, 0, capacity, factor, add, shrink_at, 0};
  // Two regions of memory. The values live in one of them; a move copies them to the other.
  int *zeros = AV_NEW(int, largest);
  array.blocks[0] = av_array(t, "block A", zeros, largest);
  array.blocks[1] = av_array(t, "block B", zeros, largest);
  av_array_extent(array.blocks[0], 0, capacity);
  av_array_extent(array.blocks[1], 0, 0);
  return array;
}

// Allocate a block with the new capacity, copy every value across, and free the old block.
static void move(DynamicArray *array, int capacity) {
  AvArray *old_block = array->blocks[array->current];
  AvArray *new_block = array->blocks[1 - array->current];
  av_array_extent(new_block, 0, capacity);
  for (int i = 0; i < array->size; i++) {
    int value = av_array_get(old_block, i);
    av_array_set(new_block, i, value);
  }
  array->copies += array->size;
  av_array_extent(old_block, 0, 0);
  array->current = 1 - array->current;
  array->capacity = capacity;
  av_set(array->t, "capacity", av_int(capacity));
  av_set(array->t, "copies", av_int(array->copies));
}

// Add a value at the end. Usually one write; now and then a move first.
static void append(DynamicArray *array, int value) {
  if (array->size == array->capacity) {
    av_notef(array->t, "The block is full: %d of %d slots", array->size, array->capacity);
    move(array, array->factor > 0 ? array->capacity * array->factor : array->capacity + array->add);
  }
  av_array_set(array->blocks[array->current], array->size, value);
  array->size++;
  av_set(array->t, "size", av_int(array->size));
}

// Remove and return the last value.
static int pop(DynamicArray *array) {
  AvArray *block = array->blocks[array->current];
  array->size--;
  int value = av_array_get(block, array->size);
  av_array_extent(block, array->size, array->capacity);
  av_set(array->t, "size", av_int(array->size));
  if (array->shrink_at > 0 && array->capacity > 1 && array->size * array->shrink_at <= array->capacity) {
    av_notef(array->t, "Only %d of %d slots are used: move to a smaller block", array->size, array->capacity);
    move(array, array->capacity / 2);
  }
  return value;
}

// The value at position `i`: one read, wherever `i` is.
static int get(DynamicArray *array, int i) { return av_array_get(array->blocks[array->current], i); }

// The largest block the operations will need, found by counting without storing anything.
static int largest_capacity(const AvJson *operations, int capacity, int factor, int add, int shrink_at) {
  int size = 0;
  int largest = capacity;
  for (int k = 0; k < av_len(operations); k++) {
    const char *name = av_at_str(av_at(operations, k), 0);
    if (strcmp(name, "append") == 0) {
      if (size == capacity) {
        capacity = factor > 0 ? capacity * factor : capacity + add;
        if (capacity > largest) largest = capacity;
      }
      size++;
    } else if (strcmp(name, "pop") == 0 && size > 0) {
      size--;
      if (shrink_at > 0 && capacity > 1 && size * shrink_at <= capacity) {
        capacity /= 2;
      }
    }
  }
  return largest;
}

static void run(const AvJson *input, AvTracer *t) {
  int capacity = (int)av_get_int(input, "capacity");
  int factor = (int)av_get_int(input, "factor");
  int add = (int)av_get_int(input, "add");
  int shrink_at = (int)av_get_int(input, "shrink_at");
  const AvJson *operations = av_get(input, "operations");
  int largest = largest_capacity(operations, capacity, factor, add, shrink_at);
  DynamicArray items = dynamic_array(t, capacity, factor, add, shrink_at, largest);
  av_set(t, "size", av_int(0));
  av_set(t, "capacity", av_int(capacity));
  av_set(t, "copies", av_int(0));
  for (int k = 0; k < av_len(operations); k++) {
    const AvJson *operation = av_at(operations, k);
    const char *name = av_at_str(operation, 0);
    if (strcmp(name, "append") == 0) {
      append(&items, (int)av_at_int(operation, 1));
    } else if (strcmp(name, "pop") == 0) {
      if (items.size > 0) {
        pop(&items);
      }
    } else {
      int i = (int)av_at_int(operation, 1);
      if (i < items.size) {
        get(&items, i);
      }
    }
  }
}

ALGOVIZ_TOPIC("linear/dynamic-array", run);
