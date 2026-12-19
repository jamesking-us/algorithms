// Generational garbage collection: most objects die young, so new objects go into a small nursery
// that is collected often and cheaply. A minor collection traces only the young objects, starting from
// the roots and from the remembered set, copies the survivors into the survivor space, and promotes an
// object that survives a second time into the old generation, which a minor collection never examines.
// The remembered set lists the old objects that point to young ones: the write barrier adds an old
// object to it whenever the program stores a pointer to a young object into it. Without the barrier, a
// young object reachable only from an old one is freed while still in use.
#include "algoviz/topic.h"

enum { NURSERY_ROW, SURVIVOR_ROW };  // rows of the young generation table
enum { ROOTS = 0 };                  // the graph node that stands for the roots

// Where an object lives.
typedef enum { IN_ROOTS, IN_NURSERY, IN_SURVIVOR, IN_OLD, FREED } Where;

typedef struct {
  AvTracer *t;
  int size;
  bool barrier;
  AvGraph *graph;
  AvGrid *young;
  AvSymbolList *old;
  AvSymbolQueue *remembered;
  AvStrs names;             // by graph node
  AV_VEC(Where) where;      // by graph node
  AV_VEC(AvInts) refs;      // the objects each one points to, in the order stored
  AvInts recorded;          // the old objects in the remembered set
  AvInts nursery;
  AvInts survivors;
  int collections;
  AvStrs explained;
} Heap;

static Heap *new_heap(int size, bool barrier, AvTracer *t) {
  Heap *heap = AV_NEW(Heap, 1);
  heap->t = t;
  heap->size = size;
  heap->barrier = barrier;
  heap->graph = av_empty_graph(t, "heap", true, NULL);
  av_graph_add_node(heap->graph, "roots");
  const char *rows[] = {"nursery", "survivor"};
  const char **slots = AV_NEW(const char *, size);
  for (int k = 0; k < size; k++) slots[k] = av_format("%d", k);
  heap->young = av_table(t, "young generation", rows, 2, slots, size);
  heap->old = av_symbol_list(t, "old generation");
  heap->remembered = av_symbol_queue(t, "remembered set");
  av_push(&heap->names, "roots");
  av_push(&heap->where, IN_ROOTS);
  av_push(&heap->refs, (AvInts){0});
  return heap;
}

static const char *name(const Heap *heap, int node) { return heap->names.items[node]; }
static Where where(const Heap *heap, int node) { return heap->where.items[node]; }
static bool young_object(const Heap *heap, int node) {
  return where(heap, node) == IN_NURSERY || where(heap, node) == IN_SURVIVOR;
}

// The node of the object with this name (the latest, if a name is reused).
static int number(const Heap *heap, const char *object) {
  for (int node = heap->names.len - 1; node > 0; node--) {
    if (strcmp(heap->names.items[node], object) == 0) return node;
  }
  av_fail("there is no object named %s", object);
}

static int old_objects(const Heap *heap) {
  int count = 0;
  for (int node = 0; node < heap->where.len; node++) count += heap->where.items[node] == IN_OLD;
  return count;
}

// Say something the first time it happens.
static void explain(Heap *heap, const char *key, const char *text) {
  if (!av_strs_contains(&heap->explained, key)) {
    av_push(&heap->explained, key);
    av_note(heap->t, text);
  }
}

static void minor(Heap *heap);

static void allocate(Heap *heap, const char *object) {
  if (heap->nursery.len == heap->size) {
    explain(heap, "full", av_format("The nursery is full: a minor collection runs before %s can be allocated", object));
    minor(heap);
  }
  const int node = av_graph_add_node(heap->graph, object);
  av_push(&heap->names, object);
  av_push(&heap->where, IN_NURSERY);
  av_push(&heap->refs, (AvInts){0});
  av_grid_set_text(heap->young, NURSERY_ROW, heap->nursery.len, object);
  av_push(&heap->nursery, node);
  av_graph_mark_node(heap->graph, node, "frontier");
}

// Store a pointer to `target` in `source`. The write barrier runs on every such store.
static void link_objects(Heap *heap, int source, int target) {
  AvInts *refs = &heap->refs.items[source];
  if (av_ints_contains(refs, target)) return;
  av_push(refs, target);
  av_graph_add_edge(heap->graph, source, target, 1);
  if (source != ROOTS && where(heap, source) == IN_OLD && young_object(heap, target)) {
    const char *from = name(heap, source);
    const char *to = name(heap, target);
    if (!heap->barrier) {
      explain(heap, "no barrier",
              av_format("%s is old and %s young, but there is no write barrier: nothing records this pointer", from, to));
    } else if (!av_ints_contains(&heap->recorded, source)) {
      av_push(&heap->recorded, source);
      av_symbol_queue_push(heap->remembered, from);
      explain(heap, "barrier",
              av_format("%s is old and now points to the young %s: the write barrier puts %s in the remembered set", from,
                        to, from));
    }
  }
}

static void unlink_objects(Heap *heap, int source, int target) {
  AvInts *refs = &heap->refs.items[source];
  const int k = av_ints_index(refs, target);
  if (k >= 0) {
    av_remove(refs, k);
    av_graph_remove_edge(heap->graph, source, target);
  }
}

// A young object the collector has not reached yet is reached now.
static void reach(Heap *heap, AvInts *reached, int node) {
  if (young_object(heap, node) && !av_ints_contains(reached, node)) {
    av_push(reached, node);
    av_graph_mark_node(heap->graph, node, "visited");
  }
}

// Trace the young objects from the roots and the remembered set, keep the survivors, free the rest.
static void minor(Heap *heap) {
  AvGraph *graph = heap->graph;
  heap->collections++;
  av_set(heap->t, "minor collections", av_int(heap->collections));
  AvInts reached = {0};
  for (int k = 0; k < av_graph_degree(graph, ROOTS); k++) reach(heap, &reached, av_graph_neighbor(graph, ROOTS, k));
  AvInts kept = {0};  // remembered objects, scanned as if they were roots
  while (!av_symbol_queue_empty(heap->remembered)) {
    const int node = number(heap, av_symbol_queue_pop(heap->remembered));
    av_push(&kept, node);
    explain(heap, "scan",
            av_format("%s is in the remembered set: the collector follows its pointers as if it were a root, "
                      "without tracing the rest of the old generation",
                      name(heap, node)));
    for (int k = 0; k < av_graph_degree(graph, node); k++) reach(heap, &reached, av_graph_neighbor(graph, node, k));
  }
  for (int scanned = 0; scanned < reached.len; scanned++) {  // the reached objects are the work list
    const int node = reached.items[scanned];
    for (int k = 0; k < av_graph_degree(graph, node); k++) reach(heap, &reached, av_graph_neighbor(graph, node, k));
  }
  AvInts promoted = {0};
  AvInts survivors = {0};
  for (int k = 0; k < reached.len; k++) {
    const int node = reached.items[k];
    if (where(heap, node) == IN_SURVIVOR) {
      heap->where.items[node] = IN_OLD;
      av_symbol_list_append(heap->old, name(heap, node));
      av_graph_mark_node(graph, node, "done");
      av_push(&promoted, node);
      explain(heap, "promote",
              av_format("%s has survived a second collection: it is promoted to the old generation and "
                        "no minor collection will look at it again",
                        name(heap, node)));
    } else {
      av_push(&survivors, node);
    }
  }
  AvInts dead = {0};
  const AvInts *spaces[] = {&heap->nursery, &heap->survivors};
  for (int s = 0; s < 2; s++) {
    for (int k = 0; k < spaces[s]->len; k++) {
      if (!av_ints_contains(&reached, spaces[s]->items[k])) av_push(&dead, spaces[s]->items[k]);
    }
  }
  for (int d = 0; d < dead.len; d++) {
    const int node = dead.items[d];
    heap->where.items[node] = FREED;
    av_graph_mark_node(graph, node, "rejected");
    const AvInts targets = av_ints_copy(&heap->refs.items[node]);
    for (int k = 0; k < targets.len; k++) unlink_objects(heap, node, targets.items[k]);
  }
  for (int k = 0; k < heap->nursery.len; k++) av_grid_clear(heap->young, NURSERY_ROW, k);
  for (int k = 0; k < heap->survivors.len; k++) av_grid_clear(heap->young, SURVIVOR_ROW, k);
  for (int k = 0; k < survivors.len; k++) {
    const int node = survivors.items[k];
    heap->where.items[node] = IN_SURVIVOR;
    av_grid_set_text(heap->young, SURVIVOR_ROW, k, name(heap, node));
    av_graph_mark_node(graph, node, "frontier");
  }
  heap->nursery.len = 0;
  heap->survivors = survivors;
  heap->recorded.len = 0;
  AvInts still = av_ints_copy(&kept);
  for (int k = 0; k < promoted.len; k++) av_push(&still, promoted.items[k]);
  for (int s = 0; s < still.len; s++) {  // old objects that still point into the young generation stay remembered
    const int node = still.items[s];
    const AvInts *refs = &heap->refs.items[node];
    bool points_young = false;
    for (int k = 0; k < refs->len; k++) points_young = points_young || young_object(heap, refs->items[k]);
    if (!av_ints_contains(&heap->recorded, node) && points_young) {
      av_push(&heap->recorded, node);
      av_symbol_queue_push(heap->remembered, name(heap, node));
    }
  }
  for (int node = 1; node < heap->names.len; node++) {
    const AvInts *refs = &heap->refs.items[node];
    for (int k = 0; k < refs->len; k++) {
      const int target = refs->items[k];
      if (where(heap, node) == IN_OLD && av_ints_contains(&dead, target)) {
        av_graph_mark_edge(graph, node, target, "rejected");
        av_notef(heap->t, "%s still points to %s, which has just been freed: no root or remembered object led the collector to it",
                 name(heap, node), name(heap, target));
      }
    }
  }
  av_set(heap->t, "last collection",
         av_str(av_format("traced %d, freed %d, promoted %d", reached.len, dead.len, promoted.len)));
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "frontier", "Young");
  av_legend(t, "visited", "Reached");
  av_legend(t, "done", "Old");
  av_legend(t, "rejected", "Freed");
  Heap *heap = new_heap((int)av_get_int(input, "nursery"), av_get_bool(input, "barrier"), t);
  const AvJson *ops = av_get(input, "ops");
  for (int k = 0; k < av_len(ops); k++) {
    const AvJson *op = av_at(ops, k);
    const char *kind = av_at_str(op, 0);
    if (strcmp(kind, "new") == 0) {
      av_set(t, "program", av_str(av_format("new %s", av_at_str(op, 1))));
      allocate(heap, av_at_str(op, 1));
    } else if (strcmp(kind, "minor") == 0) {
      av_set(t, "program", av_str("collect"));
      minor(heap);
    } else {
      const bool from_roots = strcmp(kind, "root") == 0 || strcmp(kind, "drop") == 0;
      const int source = from_roots ? ROOTS : number(heap, av_at_str(op, 1));
      const int target = number(heap, av_at_str(op, av_len(op) - 1));
      if (where(heap, source) == FREED || where(heap, target) == FREED) {
        continue;  // a real program cannot name an object it cannot reach; a script can, so skip it
      }
      av_set(t, "program",
             av_str(source == ROOTS ? av_format("%s %s", kind, av_at_str(op, 1))
                                    : av_format("%s %s -> %s", kind, av_at_str(op, 1), av_at_str(op, 2))));
      if (strcmp(kind, "root") == 0 || strcmp(kind, "link") == 0) {
        link_objects(heap, source, target);
      } else {
        unlink_objects(heap, source, target);
      }
    }
  }
  av_set(t, "program", av_null());
  const int old = old_objects(heap);
  av_notef(t, "After %d minor collections the old generation holds %d %s", heap->collections, old,
           old == 1 ? "object" : "objects");
}

ALGOVIZ_TOPIC("systems/generational-gc", run);
