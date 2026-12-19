// A stack: last in, first out. Built on an array of fixed capacity.
#include "algoviz/topic.h"

typedef struct {
  AvTracer *t;
  AvArray *items;
  int top;  // index of the newest value; -1 when the stack is empty
} Stack;

// Put a value on top. Refused when every slot is in use.
static bool push(Stack *stack, int value) {
  if (stack->top == av_array_size(stack->items) - 1) {
    av_note(stack->t, "The stack is full: push refused");
    return false;
  }
  ++stack->top;
  av_array_pointer(stack->items, "top", stack->top);
  av_array_set(stack->items, stack->top, value);
  av_array_range(stack->items, "in use", 0, stack->top);
  return true;
}

// Take the top value off and store it in *out; false if the stack is empty.
static bool pop(Stack *stack, int *out) {
  if (stack->top == -1) {
    av_note(stack->t, "The stack is empty: pop refused");
    return false;
  }
  int value = av_array_get(stack->items, stack->top);
  --stack->top;  // the value stays in its slot, but the slot is no longer in use
  av_array_pointer(stack->items, "top", stack->top);
  av_array_range(stack->items, "in use", 0, stack->top);
  *out = value;
  return true;
}

// Store the top value in *out without removing it; false if the stack is empty.
static bool peek(Stack *stack, int *out) {
  if (stack->top == -1) {
    av_note(stack->t, "The stack is empty: nothing to peek at");
    return false;
  }
  *out = av_array_get(stack->items, stack->top);
  return true;
}

static void apply(Stack *stack, const AvJson *operation) {
  const char *name = av_at_str(operation, 0);
  int value;
  if (strcmp(name, "push") == 0) {
    push(stack, (int)av_at_int(operation, 1));
  } else if (strcmp(name, "pop") == 0) {
    pop(stack, &value);
  } else if (strcmp(name, "peek") == 0) {
    peek(stack, &value);
  }
}

static void run(const AvJson *input, AvTracer *t) {
  int capacity = (int)av_get_int(input, "capacity");
  Stack stack = {t, av_array(t, "items", AV_NEW(int, capacity), capacity), -1};
  const AvJson *operations = av_get(input, "operations");
  for (int k = 0; k < av_len(operations); k++) {
    apply(&stack, av_at(operations, k));
  }
}

ALGOVIZ_TOPIC("linear/stack", run);
