// Free-list allocation: the free blocks of a heap are kept in a list in address order. A request
// takes the first block big enough (first fit), the smallest (best fit) or the largest (worst fit)
// and splits off what it needs; a freed block is merged with free neighbours.
#include "algoviz/topic.h"

typedef struct {
  const char *name;
  int address, size;
} Allocation;

typedef struct {
  AvTracer *t;
  const char *fit;
  AvArray *memory;
  AvNodes *blocks;
  AvInts start;                  // node id -> address of the free block it stands for
  AV_VEC(Allocation) allocated;  // name -> address, size
  AvNode *head;
} FreeListAllocator;

static void set_start(FreeListAllocator *a, AvNode *node, int address) {
  const int id = av_node_id(node);
  while (a->start.len <= id) av_push(&a->start, 0);
  a->start.items[id] = address;
}

static int start_of(const FreeListAllocator *a, const AvNode *node) { return a->start.items[av_node_id(node)]; }

static bool fit_is(const FreeListAllocator *a, const char *fit) { return strcmp(a->fit, fit) == 0; }

static AvNode *new_free_block(FreeListAllocator *a, int address, int size) {
  AvNode *node = av_nodes_create(a->blocks, size);
  av_node_note(node, av_format("@%d", address));
  set_start(a, node, address);
  return node;
}

static int total_free(const FreeListAllocator *a) {
  int total = 0;
  for (AvNode *node = a->head; node != NULL; node = av_node_next(node)) total += av_node_peek(node);
  return total;
}

static int largest_free(const FreeListAllocator *a) {
  int largest = 0;
  for (AvNode *node = a->head; node != NULL; node = av_node_next(node)) {
    if (largest < av_node_peek(node)) largest = av_node_peek(node);
  }
  return largest;
}

// Fragmentation at a glance: all the free space, and the most of it one request can get.
static void show_free_space(FreeListAllocator *a) {
  av_set(a->t, "total free", av_int(total_free(a)));
  av_set(a->t, "largest free block", av_int(largest_free(a)));
}

static FreeListAllocator *new_allocator(AvTracer *t, int size, const char *fit) {
  FreeListAllocator *a = AV_NEW(FreeListAllocator, 1);
  a->t = t;
  a->fit = fit;
  // The first unit of every block is its header and holds the block's size.
  int *units = AV_NEW(int, size);
  units[0] = size;
  a->memory = av_array(t, "memory", units, size);
  a->blocks = av_nodes(t, "free list", "list");
  a->head = new_free_block(a, 0, size);
  av_nodes_pointer(a->blocks, "head", a->head);
  show_free_space(a);
  return a;
}

// Reserve `size` units for `name`. Return the address, or -1 if no free block is big enough.
static int allocate(FreeListAllocator *a, const char *name, int size) {
  AvNode *prev = NULL;
  AvNode *node = a->head;
  AvNode *chosen = NULL;
  AvNode *chosen_prev = NULL;
  while (node != NULL) {
    av_nodes_pointer(a->blocks, "cur", node);
    const int block = av_node_value(node);
    if (block >= size) {
      if (fit_is(a, "first")) {
        chosen = node;
        chosen_prev = prev;
        break;
      }
      if (chosen == NULL || (fit_is(a, "best") && block < av_node_peek(chosen)) ||
          (fit_is(a, "worst") && block > av_node_peek(chosen))) {
        chosen = node;
        chosen_prev = prev;
        av_nodes_pointer(a->blocks, "choice", chosen);
      }
    }
    prev = node;
    node = av_node_next(node);
  }
  if (a->head != NULL) av_nodes_drop(a->blocks, "cur");
  if (chosen != NULL && !fit_is(a, "first")) av_nodes_drop(a->blocks, "choice");
  if (chosen == NULL) {
    av_notef(a->t, "No free block holds %d units, although %d units are free: %s fails", size, total_free(a), name);
    return -1;
  }

  const int address = start_of(a, chosen);
  const int left = av_node_peek(chosen) - size;
  if (left == 0) {
    // An exact fit: the whole block leaves the free list.
    if (chosen_prev == NULL) {
      a->head = av_node_next(chosen);
      av_nodes_pointer(a->blocks, "head", a->head);
    } else {
      av_node_set_next(chosen_prev, av_node_next(chosen));
    }
    av_nodes_free(a->blocks, chosen);
  } else {
    // Split: the front is handed out and the rest stays free.
    av_node_set_value(chosen, left);
    set_start(a, chosen, address + size);
    av_node_note(chosen, av_format("@%d", address + size));
    av_array_set(a->memory, address + size, left);
  }
  av_array_set(a->memory, address, size);
  av_array_range(a->memory, name, address, address + size - 1);
  bool replaced = false;
  for (int i = 0; i < a->allocated.len; i++) {
    if (strcmp(a->allocated.items[i].name, name) == 0) {
      a->allocated.items[i] = (Allocation){name, address, size};
      replaced = true;
    }
  }
  if (!replaced) av_push(&a->allocated, (Allocation){name, address, size});
  show_free_space(a);
  return address;
}

// Return `name`'s block to the free list, merging it with a free block on either side.
// A name that holds no block (its malloc failed) is ignored.
static void release(FreeListAllocator *a, const char *name) {
  int found = -1;
  for (int i = 0; i < a->allocated.len; i++) {
    if (strcmp(a->allocated.items[i].name, name) == 0) found = i;
  }
  if (found < 0) return;
  const int address = a->allocated.items[found].address;
  const int size = a->allocated.items[found].size;
  av_remove(&a->allocated, found);
  av_array_range(a->memory, name, 1, 0);
  // Find its place in address order: after prev, before node.
  AvNode *prev = NULL;
  AvNode *node = a->head;
  while (node != NULL && start_of(a, node) < address) {
    av_nodes_pointer(a->blocks, "cur", node);
    prev = node;
    node = av_node_next(node);
  }
  if (prev != NULL) av_nodes_drop(a->blocks, "cur");
  AvNode *block = new_free_block(a, address, size);
  av_node_set_next(block, node);
  if (prev == NULL) {
    a->head = block;
    av_nodes_pointer(a->blocks, "head", a->head);
  } else {
    av_node_set_next(prev, block);
  }

  if (node != NULL && address + size == start_of(a, node)) {
    // The block after is free too: absorb it.
    const int following = av_node_value(node);
    av_node_set_value(block, size + following);
    av_array_set(a->memory, address, size + following);
    av_array_set(a->memory, address + size, 0);  // its header is now ordinary space
    av_node_set_next(block, av_node_next(node));
    av_nodes_free(a->blocks, node);
  }
  if (prev != NULL && start_of(a, prev) + av_node_peek(prev) == address) {
    // The block before is free too: it absorbs this one.
    const int preceding = av_node_value(prev);
    const int merged = preceding + av_node_peek(block);
    av_node_set_value(prev, merged);
    av_array_set(a->memory, start_of(a, prev), merged);
    av_array_set(a->memory, address, 0);
    av_node_set_next(prev, av_node_next(block));
    av_nodes_free(a->blocks, block);
  }
  show_free_space(a);
}

static void run(const AvJson *input, AvTracer *t) {
  FreeListAllocator *allocator = new_allocator(t, (int)av_get_int(input, "size"), av_get_str(input, "fit"));
  const AvJson *requests = av_get(input, "requests");
  for (int k = 0; k < av_len(requests); k++) {
    const AvJson *request = av_at(requests, k);
    const char *kind = av_at_str(request, 0);
    if (strcmp(kind, "malloc") == 0) {
      allocate(allocator, av_at_str(request, 1), (int)av_at_int(request, 2));
    } else if (strcmp(kind, "free") == 0) {
      release(allocator, av_at_str(request, 1));
    }
  }
}

ALGOVIZ_TOPIC("systems/free-list-allocation", run);
