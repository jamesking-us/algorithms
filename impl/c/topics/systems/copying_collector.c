// Copying collection (Cheney's algorithm): copy the objects the roots refer to into an empty
// to-space, then sweep a scan pointer through to-space, copying whatever each copied object refers
// to. Each copy leaves a forwarding address behind, so an object is copied once however many
// pointers lead to it. What is left in from-space is garbage, and the whole space is free at once.
#include "algoviz/topic.h"

enum { NUL = -1 };  // a pointer to nothing

// Two semispaces of words. An object is a header word holding its number of pointer fields,
// followed by the fields, each the address of another object in the same space or NUL.
typedef struct {
  AvStrs names;      // the objects' names, with where each starts in from-space
  AvInts addresses;
  AvArray *from_space;
  AvArray *to_space;
  AvArray *roots;
  const char **name_at;  // from-space address -> the name of the object starting there
  bool *forwarded;       // the tag that tells a forwarding address from a header
  int free;              // the next free word in to-space
} Cheney;

static int address_of(const Cheney *heap, const char *name) {
  const int k = av_strs_index(&heap->names, name);
  if (k < 0) av_fail("no object named %s", name);
  return heap->addresses.items[k];
}

// Lay the objects out one after another and turn the names in their fields into addresses.
static AvInts layout(Cheney *heap, const AvJson *objects) {
  int at = 0;
  for (int k = 0; k < av_len(objects); k++) {
    const AvJson *object = av_at(objects, k);
    const char *name = av_at_str(object, 0);
    const int existing = av_strs_index(&heap->names, name);
    if (existing >= 0) {
      heap->addresses.items[existing] = at;
    } else {
      av_push(&heap->names, name);
      av_push(&heap->addresses, at);
    }
    at += 1 + av_len(av_at(object, 1));
  }
  AvInts words = {0};
  for (int k = 0; k < av_len(objects); k++) {
    const AvJson *fields = av_at(av_at(objects, k), 1);
    av_push(&words, av_len(fields));
    for (int f = 0; f < av_len(fields); f++) {
      const AvJson *target = av_at(fields, f);
      const int word = av_is_null(target) ? NUL : address_of(heap, av_as_str(target));
      av_push(&words, word);
    }
  }
  return words;
}

static AvInts root_addresses(const Cheney *heap, const AvJson *roots) {
  AvInts addresses = {0};
  for (int k = 0; k < av_len(roots); k++) {
    const AvJson *name = av_at(roots, k);
    const int address = av_is_null(name) ? NUL : address_of(heap, av_as_str(name));
    av_push(&addresses, address);
  }
  return addresses;
}

static Cheney *new_cheney(AvTracer *t, const AvJson *objects, const AvJson *roots) {
  Cheney *heap = AV_NEW(Cheney, 1);
  const AvInts words = layout(heap, objects);
  heap->from_space = av_array(t, "from-space", words.items, words.len);
  const int size = av_array_size(heap->from_space);
  heap->to_space = av_array(t, "to-space", AV_NEW(int, size), size);
  const AvInts addresses = root_addresses(heap, roots);
  heap->roots = av_array(t, "roots", addresses.items, addresses.len);
  heap->name_at = AV_NEW(const char *, size);
  for (int k = 0; k < av_len(objects); k++) {
    const AvJson *object = av_at(objects, k);
    const char *name = av_at_str(object, 0);
    const int at = address_of(heap, name);
    heap->name_at[at] = name;
    av_array_range(heap->from_space, name, at, at + av_len(av_at(object, 1)));
  }
  av_array_extent(heap->to_space, 0, size);
  heap->forwarded = AV_NEW(bool, size);
  return heap;
}

// The to-space address of the object at from-space address p, copying it if this is the first visit.
static int forward(Cheney *heap, int p) {
  if (heap->forwarded[p]) {
    return av_array_get(heap->from_space, p);  // copied already: its header now holds the new address
  }
  const int next = heap->free;
  const int fields = av_array_get(heap->from_space, p);
  av_array_set(heap->to_space, next, fields);
  for (int k = 1; k <= fields; k++) {
    const int word = av_array_get(heap->from_space, p + k);
    av_array_set(heap->to_space, next + k, word);
  }
  heap->free = next + fields + 1;
  av_array_pointer(heap->to_space, "free", heap->free);
  if (heap->name_at[p] == NULL) av_fail("no object at %d", p);
  av_array_range(heap->to_space, heap->name_at[p], next, next + fields);
  for (int k = 0; k <= fields; k++) {
    av_array_mark(heap->to_space, next + k, "frontier");
  }
  av_array_set(heap->from_space, p, next);  // leave the forwarding address in the old header
  heap->forwarded[p] = true;
  av_array_mark(heap->from_space, p, "done");
  return next;
}

// Evacuate everything reachable into to-space. Return the number of words copied.
static int collect(Cheney *heap) {
  for (int i = 0; i < av_array_size(heap->roots); i++) {
    const int root = av_array_get(heap->roots, i);
    if (root != NUL) {
      const int moved = forward(heap, root);
      av_array_set(heap->roots, i, moved);
    }
  }
  int scan = 0;
  av_array_pointer(heap->to_space, "scan", scan);
  while (scan < heap->free) {
    // Between scan and free lie copied objects whose fields still point into from-space.
    const int fields = av_array_get(heap->to_space, scan);
    for (int k = 1; k <= fields; k++) {
      const int target = av_array_get(heap->to_space, scan + k);
      if (target != NUL) {
        const int moved = forward(heap, target);
        av_array_set(heap->to_space, scan + k, moved);
      }
    }
    for (int k = 0; k <= fields; k++) {
      av_array_mark(heap->to_space, scan + k, "visited");
    }
    scan += fields + 1;
    av_array_pointer(heap->to_space, "scan", scan);
  }
  return heap->free;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "frontier", "Copied, fields not yet scanned");
  av_legend(t, "visited", "Copied and scanned");
  av_legend(t, "done", "Forwarding address");
  Cheney *heap = new_cheney(t, av_get(input, "objects"), av_get(input, "roots"));
  const int size = av_array_size(heap->from_space);
  const int copied = collect(heap);
  av_set(t, "copied", av_str(av_format("%d of %d words", copied, size)));
  av_notef(t,
           "Every reachable object is in to-space; the other %d words of from-space were garbage. The spaces now "
           "swap roles",
           size - copied);
  av_array_extent(heap->from_space, 0, size);
}

ALGOVIZ_TOPIC("systems/copying-collector", run);
