// Tri-colour incremental marking: the collector marks a few objects at a time while the program
// (the mutator) keeps running. White objects are not reached yet, grey ones are reached but their
// fields are not yet scanned, and black ones are done. A write barrier stops the mutator from hiding
// a white object behind a black one, where the collector would never look.
#include "algoviz/topic.h"

typedef enum { WHITE, GREY, BLACK } Colour;

typedef AV_VEC(AvNode *) NodeList;

// An object graph, its roots and the collector's colours, with the grey objects in a worklist.
typedef struct {
  AvTracer *t;
  const char *barrier;  // "none", "insertion" (Dijkstra) or "deletion" (Yuasa)
  AvNodes *objects;
  AvText *grey;
  NodeList all;  // every object, in order of allocation
  AvStrs named_keys;
  NodeList named_nodes;
  AvStrs name;
  AV_VEC(AvStrs) fields;  // each object's fields, in order of first use
  AV_VEC(Colour) colour;
  NodeList roots;
  NodeList pending;  // the grey worklist, first in first out
} Collector;

static Collector *new_collector(AvTracer *t, const char *barrier) {
  Collector *gc = AV_NEW(Collector, 1);
  gc->t = t;
  gc->barrier = barrier;
  gc->objects = av_nodes(t, "heap", "tree");
  gc->grey = av_text(t, "grey worklist", "");
  return gc;
}

static AvNode *allocate(Collector *gc, const char *name) {
  AvNode *obj = av_nodes_create_label(gc->objects, 0, name);
  av_push(&gc->all, obj);
  const int k = av_strs_index(&gc->named_keys, name);
  if (k >= 0) {
    gc->named_nodes.items[k] = obj;
  } else {
    av_push(&gc->named_keys, name);
    av_push(&gc->named_nodes, obj);
  }
  av_push(&gc->name, name);
  av_push(&gc->fields, (AvStrs){0});
  av_push(&gc->colour, WHITE);
  return obj;
}

static void link_field(Collector *gc, AvNode *holder, const char *field, AvNode *target) {
  AvStrs *fields = &gc->fields.items[av_node_id(holder)];
  if (!av_strs_contains(fields, field)) {
    av_push(fields, field);
  }
  av_node_set_child(holder, field, target);
}

// Turn a white object grey: it is reachable, and its fields still need scanning.
static void shade(Collector *gc, AvNode *obj) {
  if (obj == NULL || gc->colour.items[av_node_id(obj)] != WHITE) {
    return;
  }
  gc->colour.items[av_node_id(obj)] = GREY;
  av_node_mark(obj, "frontier");
  av_push(&gc->pending, obj);
  av_text_append(gc->grey, gc->name.items[av_node_id(obj)]);
}

// Marking begins: every object a root refers to is grey, everything else white.
static void start(Collector *gc) {
  for (int k = 0; k < gc->roots.len; k++) {
    shade(gc, gc->roots.items[k]);
  }
}

// One increment of marking: scan up to `budget` grey objects. Return how many were scanned.
static int step(Collector *gc, int budget) {
  av_enter_with(gc->t, "collector", {"budget", av_int(budget)});
  int scanned = 0;
  while (scanned < budget && gc->pending.len > 0) {
    AvNode *obj = gc->pending.items[0];
    av_remove(&gc->pending, 0);
    av_text_remove(gc->grey, 0, 1);
    const AvStrs *fields = &gc->fields.items[av_node_id(obj)];
    for (int f = 0; f < fields->len; f++) {
      shade(gc, av_node_child(obj, fields->items[f]));
    }
    gc->colour.items[av_node_id(obj)] = BLACK;
    av_node_mark(obj, "visited");
    scanned++;
  }
  av_exit(gc->t);
  return scanned;
}

// The mutator runs `holder.field = target` while marking is under way, through the write barrier.
static void write_field(Collector *gc, AvNode *holder, const char *field, AvNode *target) {
  const char *holder_name = gc->name.items[av_node_id(holder)];
  av_enter_with(gc->t, "mutator",
                {"write", av_str(av_format("%s.%s = %s", holder_name, field,
                                           target == NULL ? "null" : gc->name.items[av_node_id(target)]))});
  if (strcmp(gc->barrier, "insertion") == 0) {
    shade(gc, target);  // Dijkstra: never let a black object point to a white one
  } else if (strcmp(gc->barrier, "deletion") == 0) {
    shade(gc, av_node_child(holder, field));  // Yuasa: whatever was reachable when marking began stays so
  }
  link_field(gc, holder, field, target);
  if (target != NULL && gc->colour.items[av_node_id(holder)] == BLACK && gc->colour.items[av_node_id(target)] == WHITE) {
    av_notef(gc->t, "Black %s now points to white %s, and the collector never scans a black object again", holder_name,
             gc->name.items[av_node_id(target)]);
  }
  av_exit(gc->t);
}

// Which objects the program can still reach from its roots, untraced.
static bool *reachable(const Collector *gc) {
  bool *seen = AV_NEW(bool, gc->all.len);
  NodeList pending = {0};
  for (int k = 0; k < gc->roots.len; k++) av_push(&pending, gc->roots.items[k]);
  while (pending.len > 0) {
    AvNode *obj = av_pop(&pending);
    if (seen[av_node_id(obj)]) {
      continue;
    }
    seen[av_node_id(obj)] = true;
    const AvStrs *fields = &gc->fields.items[av_node_id(obj)];
    for (int f = 0; f < fields->len; f++) {
      AvNode *target = av_node_child(obj, fields->items[f]);
      if (target != NULL) {
        av_push(&pending, target);
      }
    }
  }
  return seen;
}

// The first reachable object, in allocation order, with a field that points to `obj`.
static AvNode *holder_of(const Collector *gc, AvNode *obj, const bool *live) {
  for (int k = 0; k < gc->all.len; k++) {
    AvNode *holder = gc->all.items[k];
    if (live[av_node_id(holder)]) {
      const AvStrs *fields = &gc->fields.items[av_node_id(holder)];
      for (int f = 0; f < fields->len; f++) {
        if (av_node_child(holder, fields->items[f]) == obj) {
          return holder;
        }
      }
    }
  }
  return obj;
}

// Scan the remaining grey objects, then sweep: free every white object and turn black ones
// white for the next collection. Return the names of the objects freed.
static AvStrs finish(Collector *gc) {
  while (gc->pending.len > 0) {
    step(gc, gc->pending.len);
  }
  av_note(gc->t, "No grey objects are left, so marking is over. Sweep: free every object that is still white");
  const bool *live = reachable(gc);
  AvStrs freed = {0};
  for (int k = 0; k < gc->all.len; k++) {
    AvNode *obj = gc->all.items[k];
    if (gc->colour.items[av_node_id(obj)] == WHITE) {
      if (live[av_node_id(obj)]) {
        AvNode *holder = holder_of(gc, obj, live);
        av_notef(gc->t, "%s is still white, so it is freed, but %s points to it: the program is left holding a dangling pointer",
                 gc->name.items[av_node_id(obj)], gc->name.items[av_node_id(holder)]);
      }
      av_node_mark(obj, "rejected");
      av_nodes_free(gc->objects, obj);
      av_push(&freed, gc->name.items[av_node_id(obj)]);
    } else {
      gc->colour.items[av_node_id(obj)] = WHITE;
      av_node_mark(obj, "idle");
    }
  }
  return freed;
}

static AvNode *named(const Collector *gc, const char *name) {
  const int k = av_strs_index(&gc->named_keys, name);
  if (k < 0) av_fail("there is no object named %s", name);
  return gc->named_nodes.items[k];
}

static void add_root(Collector *gc, const char *variable, const char *name) {
  av_push(&gc->roots, named(gc, name));
  av_nodes_pointer(gc->objects, variable, named(gc, name));
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "frontier", "Grey");
  av_legend(t, "visited", "Black");
  av_legend(t, "rejected", "White: garbage");
  Collector *gc = new_collector(t, av_get_str(input, "barrier"));
  const AvJson *objects = av_get(input, "objects");
  for (int k = 0; k < av_len(objects); k++) {
    allocate(gc, av_at_str(objects, k));
  }
  const AvJson *fields = av_get(input, "fields");
  for (int k = 0; k < av_len(fields); k++) {
    const AvJson *field = av_at(fields, k);
    link_field(gc, named(gc, av_at_str(field, 0)), av_at_str(field, 1), named(gc, av_at_str(field, 2)));
  }
  const AvJson *roots = av_get(input, "roots");
  for (int k = 0; k < av_len(roots); k++) {
    const AvJson *root = av_at(roots, k);
    add_root(gc, av_at_str(root, 0), av_at_str(root, 1));
  }
  av_set(t, "write barrier", av_str(av_get_str(input, "barrier")));
  start(gc);
  const AvJson *steps = av_get(input, "steps");
  for (int k = 0; k < av_len(steps); k++) {
    const AvJson *s = av_at(steps, k);
    const char *kind = av_at_str(s, 0);
    if (strcmp(kind, "mark") == 0) {
      step(gc, (int)av_at_int(s, 1));
    } else if (strcmp(kind, "write") == 0) {
      AvNode *target = av_is_null(av_at(s, 3)) ? NULL : named(gc, av_at_str(s, 3));
      write_field(gc, named(gc, av_at_str(s, 1)), av_at_str(s, 2), target);
    }
  }
  const AvStrs freed = finish(gc);
  av_set(t, "freed", av_int(freed.len));
}

ALGOVIZ_TOPIC("systems/tri-colour-marking", run);
