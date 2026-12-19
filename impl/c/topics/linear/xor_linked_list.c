// An XOR linked list: a doubly linked list in which each node keeps one link, the address of
// the node before it xor the address of the node after it.
#include "algoviz/topic.h"

enum {
  VALUE = 0,  // the rows of the memory table
  LINK = 1,
  NONE = 0,  // the address of no node
};

// x written in `width` binary digits.
static const char *binary(int x, int width) {
  char *digits = AV_NEW(char, width + 1);
  for (int k = width - 1; k >= 0; k--) {
    digits[width - 1 - k] = ((x >> k) & 1) == 1 ? '1' : '0';
  }
  return digits;
}

// The number of binary digits in x.
static int bit_length(int x) {
  int length = 0;
  while (x > 0) {
    length++;
    x >>= 1;
  }
  return length;
}

// A list of integers stored in a small memory of numbered cells.
//
// The node at address a keeps its value in memory[value][a] and, in memory[link][a],
// prev xor next: the addresses of its two neighbours combined into one number. Address 0
// means no node, so the ends of the list keep the address of their only neighbour.
typedef struct {
  AvTracer *t;
  int capacity;
  int width;
  AvGrid *memory;
  AvInts free_addresses;  // the allocator hands out the first free address
  bool *used;
  int head;
  int tail;
  int count;
} XorLinkedList;

static XorLinkedList xor_linked_list(AvTracer *t, int capacity, AvInts addresses) {
  const char **labels = AV_NEW(const char *, capacity);
  for (int a = 1; a <= capacity; a++) {
    labels[a - 1] = av_format("%d", a);
  }
  XorLinkedList list = {0};
  list.t = t;
  list.capacity = capacity;
  list.width = bit_length(capacity) > 4 ? bit_length(capacity) : 4;
  list.memory = av_table(t, "memory", ((const char *const[]){"value", "link"}), 2, labels, capacity);
  list.free_addresses = addresses;
  list.used = AV_NEW(bool, capacity + 1);
  av_legend(t, "active", "Current node");
  av_legend(t, "visited", "Passed");
  return list;
}

static int allocate(XorLinkedList *list) {
  int address = list->free_addresses.items[0];
  av_remove(&list->free_addresses, 0);
  list->used[address] = true;
  return address;
}

static void release(XorLinkedList *list, int address) {
  av_grid_clear(list->memory, VALUE, address - 1);
  av_grid_clear(list->memory, LINK, address - 1);
  list->used[address] = false;
  av_insert(&list->free_addresses, 0, address);
}

static void show_ends(XorLinkedList *list) {
  av_set(list->t, "relink", av_null());
  av_set(list->t, "head", av_int(list->head));
  av_set(list->t, "tail", av_int(list->tail));
}

// Replace neighbour `old` by `fresh` in the link at `address`: link xor old xor fresh.
static void relink(XorLinkedList *list, int address, int old, int fresh) {
  int link = av_grid_get(list->memory, LINK, address - 1);
  int w = list->width;
  int changed = link ^ old ^ fresh;
  av_set(list->t, "relink",
         av_str(av_format("%s xor %s xor %s = %s", binary(link, w), binary(old, w), binary(fresh, w), binary(changed, w))));
  av_grid_set(list->memory, LINK, address - 1, changed);
}

// Add a value before the head. Returns false if memory is full.
static bool push_front(XorLinkedList *list, int value) {
  if (list->free_addresses.len == 0) {
    av_note(list->t, "No free address: memory is full");
    return false;
  }
  int address = allocate(list);
  av_grid_set(list->memory, VALUE, address - 1, value);
  av_grid_set(list->memory, LINK, address - 1, NONE ^ list->head);  // no node before it, the old head after it
  if (list->head != NONE) {
    relink(list, list->head, NONE, address);  // the old head's prev was 0 and is now the new node
  } else {
    list->tail = address;
  }
  list->head = address;
  list->count++;
  show_ends(list);
  return true;
}

// Add a value after the tail. Returns false if memory is full.
static bool push_back(XorLinkedList *list, int value) {
  if (list->free_addresses.len == 0) {
    av_note(list->t, "No free address: memory is full");
    return false;
  }
  int address = allocate(list);
  av_grid_set(list->memory, VALUE, address - 1, value);
  av_grid_set(list->memory, LINK, address - 1, list->tail ^ NONE);  // the old tail before it, no node after it
  if (list->tail != NONE) {
    relink(list, list->tail, NONE, address);  // the old tail's next was 0 and is now the new node
  } else {
    list->head = address;
  }
  list->tail = address;
  list->count++;
  show_ends(list);
  return true;
}

// Remove the head and store its value in *out; false if the list is empty.
static bool pop_front(XorLinkedList *list, int *out) {
  if (list->head == NONE) {
    av_note(list->t, "The list is empty");
    return false;
  }
  int address = list->head;
  int value = av_grid_get(list->memory, VALUE, address - 1);
  int after = av_grid_get(list->memory, LINK, address - 1) ^ NONE;  // the head has no node before it
  if (after != NONE) {
    relink(list, after, address, NONE);
  } else {
    list->tail = NONE;
  }
  list->head = after;
  release(list, address);
  list->count--;
  show_ends(list);
  *out = value;
  return true;
}

// Remove the tail and store its value in *out; false if the list is empty.
static bool pop_back(XorLinkedList *list, int *out) {
  if (list->tail == NONE) {
    av_note(list->t, "The list is empty");
    return false;
  }
  int address = list->tail;
  int value = av_grid_get(list->memory, VALUE, address - 1);
  int before = av_grid_get(list->memory, LINK, address - 1) ^ NONE;  // the tail has no node after it
  if (before != NONE) {
    relink(list, before, address, NONE);
  } else {
    list->head = NONE;
  }
  list->tail = before;
  release(list, address);
  list->count--;
  show_ends(list);
  *out = value;
  return true;
}

// The values met going from `cur` away from its neighbour `prev`, to the end of the list.
//
// At each node the address ahead is prev xor link: knowing where we came from cancels
// it out of the link and leaves where we go next.
static AvInts walk(XorLinkedList *list, int prev, int cur) {
  AvInts values = {0};
  AvInts passed = {0};
  const char *shown = "";
  int steps = 0;
  while (cur != NONE && steps < list->count) {
    if (cur > list->capacity || !list->used[cur]) {
      av_notef(list->t, "Address %d holds no node: the two addresses were not neighbours", cur);
      break;
    }
    av_set(list->t, "prev", av_int(prev));
    av_set(list->t, "cur", av_int(cur));
    av_grid_mark(list->memory, VALUE, cur - 1, "active");
    av_push(&values, av_grid_get(list->memory, VALUE, cur - 1));
    shown = av_format("%s%s%d", shown, values.len > 1 ? " " : "", av_last(&values));
    av_set(list->t, "values", av_str(shown));
    int link = av_grid_get(list->memory, LINK, cur - 1);
    int ahead = prev ^ link;
    int w = list->width;
    av_set(list->t, "next",
           av_str(av_format("prev xor link = %s xor %s = %s = %d", binary(prev, w), binary(link, w), binary(ahead, w),
                            ahead)));
    av_grid_mark(list->memory, VALUE, cur - 1, "visited");
    av_push(&passed, cur);
    prev = cur;
    cur = ahead;
    steps++;
  }
  for (int k = 0; k < passed.len; k++) {
    av_grid_mark(list->memory, VALUE, passed.items[k] - 1, "idle");
  }
  static const char *const names[] = {"prev", "cur", "next"};
  for (int k = 0; k < 3; k++) {
    av_set(list->t, names[k], av_null());
  }
  return values;
}

// Head to tail: start at the head, with 0 as the node before it.
static AvInts forward(XorLinkedList *list) {
  av_note(list->t, "Forward: start at the head, whose previous address is 0");
  return walk(list, NONE, list->head);
}

// Tail to head: the same walk, started from the other end.
static AvInts backward(XorLinkedList *list) {
  av_note(list->t, "Backward: the same steps, starting at the tail with 0 as the node after it");
  return walk(list, NONE, list->tail);
}

// Try to walk from one address alone. Its link mixes two unknown addresses.
static void start(XorLinkedList *list, int address) {
  if (address > list->capacity || !list->used[address]) {
    av_notef(list->t, "Address %d holds no node", address);
    return;
  }
  av_grid_mark(list->memory, VALUE, address - 1, "active");
  int link = av_grid_get(list->memory, LINK, address - 1);
  int w = list->width;
  const char *shown = binary(link, w);
  int pairs = 0;
  for (int a = 0; a < (1 << w); a++) {
    int b = a ^ link;
    if (a <= b && pairs < 4) {
      shown = av_format("%s = %s xor %s", shown, binary(a, w), binary(b, w));
      pairs++;
    }
  }
  av_set(list->t, "link", av_str(shown));
  av_notef(list->t,
           "Only address %d: its link %d is prev xor next, one number for two unknowns, so neither neighbour can be "
           "found",
           address, link);
  av_grid_mark(list->memory, VALUE, address - 1, "idle");
  av_set(list->t, "link", av_null());
}

static void run(const AvJson *input, AvTracer *t) {
  AvInts addresses = {0};
  const AvJson *list = av_get(input, "addresses");
  for (int k = 0; k < av_len(list); k++) {
    av_push(&addresses, (int)av_at_int(list, k));
  }
  XorLinkedList items = xor_linked_list(t, (int)av_get_int(input, "capacity"), addresses);
  const AvJson *operations = av_get(input, "operations");
  for (int k = 0; k < av_len(operations); k++) {
    const AvJson *operation = av_at(operations, k);
    const char *name = av_at_str(operation, 0);
    int value;
    if (strcmp(name, "push_front") == 0) {
      push_front(&items, (int)av_at_int(operation, 1));
    } else if (strcmp(name, "push_back") == 0) {
      push_back(&items, (int)av_at_int(operation, 1));
    } else if (strcmp(name, "pop_front") == 0) {
      pop_front(&items, &value);
    } else if (strcmp(name, "pop_back") == 0) {
      pop_back(&items, &value);
    } else if (strcmp(name, "forward") == 0) {
      forward(&items);
    } else if (strcmp(name, "backward") == 0) {
      backward(&items);
    } else if (strcmp(name, "start") == 0) {
      start(&items, (int)av_at_int(operation, 1));
    } else if (strcmp(name, "walk") == 0) {
      walk(&items, (int)av_at_int(operation, 1), (int)av_at_int(operation, 2));
    }
  }
}

ALGOVIZ_TOPIC("linear/xor-linked-list", run);
