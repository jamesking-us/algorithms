// Buddy allocator: a heap of 2^k units is handed out in blocks whose sizes are powers of two. A
// request is rounded up to a power of two, and a larger free block is split in halves, called
// buddies, until one half is the right size. When a block is freed and its buddy is free and whole,
// the two merge back into the block they were split from.
#include "algoviz/topic.h"

typedef struct {
  int address, order;
  AvNode *node;
} Block;

typedef struct {
  const char *name;
  int address, order, units;
} Allocation;

typedef struct {
  AvTracer *t;
  int top;  // the heap is one block of 2^top units
  AvArray *memory;
  AvNodes *tree;
  AvBuckets *free_lists;
  AV_VEC(Block) blocks;          // (address, order) -> the block's node
  AV_VEC(Allocation) allocated;  // name -> address, order, units asked for
  int wasted;
} BuddyAllocator;

// The smallest k with 2^k >= units.
static int order_for(int units) {
  int order = 0;
  while ((1 << order) < units) order++;
  return order;
}

static int block_index(const BuddyAllocator *a, int address, int order) {
  for (int k = 0; k < a->blocks.len; k++) {
    if (a->blocks.items[k].address == address && a->blocks.items[k].order == order) return k;
  }
  av_fail("no block at %d of order %d", address, order);
}

static AvNode *block_at(const BuddyAllocator *a, int address, int order) {
  return a->blocks.items[block_index(a, address, order)].node;
}

static AvNode *new_block(BuddyAllocator *a, int address, int order) {
  AvNode *node = av_nodes_create(a->tree, 1 << order);
  av_node_note(node, av_format("@%d", address));
  av_push(&a->blocks, (Block){address, order, node});
  return node;
}

static AvNode *take(BuddyAllocator *a, int address, int order) {
  const int k = block_index(a, address, order);
  AvNode *node = a->blocks.items[k].node;
  av_remove(&a->blocks, k);
  return node;
}

static BuddyAllocator *new_allocator(AvTracer *t, int size) {
  BuddyAllocator *a = AV_NEW(BuddyAllocator, 1);
  a->t = t;
  a->top = order_for(size);
  // The first unit of every block, free or allocated, holds the block's size.
  int *units = AV_NEW(int, size);
  units[0] = size;
  a->memory = av_array(t, "memory", units, size);
  a->tree = av_nodes(t, "blocks", "tree");
  a->free_lists = av_buckets(t, "free lists", a->top + 1);  // list k holds the free blocks of 2^k units
  AvNode *root = new_block(a, 0, a->top);
  av_nodes_pointer(a->tree, "root", root);
  av_buckets_put_label(a->free_lists, a->top, 0, "@0");
  return a;
}

// Give `name` a block of at least `units` units. Return its address, or -1.
static int allocate(BuddyAllocator *a, const char *name, int units) {
  const int order = order_for(units);
  int k = order;
  while (k <= a->top) {
    av_buckets_probe(a->free_lists, k);
    if (av_buckets_size(a->free_lists, k) > 0) break;
    k++;  // nothing free of this size: look at the next size up
  }
  if (k > a->top) {
    av_notef(a->t, "No free block has %d or more units: %s fails", 1 << order, name);
    return -1;
  }

  const int address = av_buckets_key(a->free_lists, k, 0);
  av_buckets_remove(a->free_lists, k, 0);
  while (k > order) {
    // Split: keep the lower half and put its buddy, the upper half, on the free list.
    k--;
    const int buddy = address + (1 << k);
    AvNode *parent = block_at(a, address, k + 1);
    av_node_mark(parent, "visited");
    AvNode *lower = new_block(a, address, k);
    av_node_set_left(parent, lower);
    AvNode *upper = new_block(a, buddy, k);
    av_node_set_right(parent, upper);
    av_array_set(a->memory, address, 1 << k);
    av_array_set(a->memory, buddy, 1 << k);
    av_buckets_put_label(a->free_lists, k, buddy, av_format("@%d", buddy));
  }
  av_node_mark(block_at(a, address, order), "done");
  av_array_range(a->memory, name, address, address + (1 << order) - 1);
  bool replaced = false;
  for (int i = 0; i < a->allocated.len; i++) {
    if (strcmp(a->allocated.items[i].name, name) == 0) {
      a->allocated.items[i] = (Allocation){name, address, order, units};
      replaced = true;
    }
  }
  if (!replaced) av_push(&a->allocated, (Allocation){name, address, order, units});
  a->wasted += (1 << order) - units;
  av_set(a->t, "wasted inside blocks", av_int(a->wasted));
  return address;
}

// Return `name`'s block, merging it with its buddy for as long as the buddy is free.
// A name that holds no block is ignored.
static void release(BuddyAllocator *a, const char *name) {
  int found_name = -1;
  for (int i = 0; i < a->allocated.len; i++) {
    if (strcmp(a->allocated.items[i].name, name) == 0) found_name = i;
  }
  if (found_name < 0) return;
  const Allocation held = a->allocated.items[found_name];
  int address = held.address;
  int order = held.order;
  av_remove(&a->allocated, found_name);
  a->wasted -= (1 << order) - held.units;
  av_set(a->t, "wasted inside blocks", av_int(a->wasted));
  av_array_range(a->memory, name, 1, 0);
  av_node_mark(block_at(a, address, order), "idle");
  while (order < a->top) {
    const int buddy = address ^ (1 << order);  // the other half of the block this one was split from
    av_buckets_probe(a->free_lists, order);
    int found = -1;
    for (int i = 0; i < av_buckets_size(a->free_lists, order); i++) {
      if (av_buckets_key(a->free_lists, order, i) == buddy) {
        found = i;
        break;
      }
    }
    if (found < 0) break;  // the buddy is in use, or split: no merge
    av_buckets_remove(a->free_lists, order, found);
    const int low = address < buddy ? address : buddy;
    av_array_set(a->memory, address < buddy ? buddy : address, 0);  // the upper half's header becomes ordinary space
    av_array_set(a->memory, low, 1 << (order + 1));
    av_nodes_free(a->tree, take(a, low, order));
    av_nodes_free(a->tree, take(a, low + (1 << order), order));
    av_node_mark(block_at(a, low, order + 1), "idle");
    address = low;
    order++;
  }
  av_buckets_put_label(a->free_lists, order, address, av_format("@%d", address));
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "done", "Allocated");
  av_legend(t, "visited", "Split");
  BuddyAllocator *allocator = new_allocator(t, (int)av_get_int(input, "size"));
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

ALGOVIZ_TOPIC("systems/buddy-allocator", run);
