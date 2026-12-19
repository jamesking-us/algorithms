// Reference counting: every object counts the references to it. Storing a reference adds one,
// overwriting or dropping one takes one away, and an object whose count falls to 0 is freed at
// once, which releases everything it refers to in turn. A cycle keeps its own counts above 0.
#include "algoviz/topic.h"

typedef AV_VEC(AvNode *) NodeList;

// Objects with named fields, and the program's variables that refer to them.
typedef struct {
  AvTracer *t;
  AvNodes *objects;
  NodeList live;          // allocated objects, in order of creation
  AvStrs named_keys;      // the same, by name
  NodeList named_nodes;
  AvStrs name;            // node id -> name
  AvInts count;           // node id -> reference count
  AV_VEC(AvStrs) fields;  // node id -> its fields, in order of first use
  AV_VEC(AvStrs) weak;    // node id -> the fields that hold a weak reference
  AvStrs order;           // variable names in order of first use
  NodeList variables;     // by variable, in the same order
} Heap;

static void release(Heap *heap, AvNode *obj);

static Heap *new_heap(AvTracer *t) {
  Heap *heap = AV_NEW(Heap, 1);
  heap->t = t;
  heap->objects = av_nodes(t, "heap", "tree");
  return heap;
}

// A new object. Its count is 0 until something refers to it.
static AvNode *allocate(Heap *heap, const char *name) {
  AvNode *obj = av_nodes_create_label(heap->objects, 0, name);
  av_push(&heap->live, obj);
  const int k = av_strs_index(&heap->named_keys, name);
  if (k >= 0) {
    heap->named_nodes.items[k] = obj;
  } else {
    av_push(&heap->named_keys, name);
    av_push(&heap->named_nodes, obj);
  }
  av_push(&heap->name, name);
  av_push(&heap->count, 0);
  av_push(&heap->fields, (AvStrs){0});
  av_push(&heap->weak, (AvStrs){0});
  return obj;
}

static void retain(Heap *heap, AvNode *obj) {
  if (obj == NULL) {
    return;
  }
  heap->count.items[av_node_id(obj)]++;
  av_node_note(obj, av_format("rc=%d", heap->count.items[av_node_id(obj)]));
}

static bool is_weak(const Heap *heap, const AvNode *obj, const char *field) {
  return av_strs_contains(&heap->weak.items[av_node_id(obj)], field);
}

// A weak reference does not keep its target alive; when the target goes, it becomes null.
static void clear_weak_references_to(Heap *heap, AvNode *obj) {
  for (int h = 0; h < heap->live.len; h++) {
    AvNode *holder = heap->live.items[h];
    const AvStrs *fields = &heap->fields.items[av_node_id(holder)];
    for (int f = 0; f < fields->len; f++) {
      const char *field = fields->items[f];
      if (is_weak(heap, holder, field) && av_node_child(holder, field) == obj) {
        av_node_set_child(holder, field, NULL);
      }
    }
  }
}

// Release every strong reference the object holds, which may free more objects, then the object.
static void free_object(Heap *heap, AvNode *obj) {
  av_enter_with(heap->t, "free", {"object", av_str(heap->name.items[av_node_id(obj)])});
  const AvStrs fields = heap->fields.items[av_node_id(obj)];
  for (int f = 0; f < fields.len; f++) {
    const char *field = fields.items[f];
    AvNode *target = av_node_child(obj, field);
    if (target != NULL && !is_weak(heap, obj, field)) {
      av_node_set_child(obj, field, NULL);
      release(heap, target);
    }
  }
  clear_weak_references_to(heap, obj);
  av_nodes_free(heap->objects, obj);
  for (int k = 0; k < heap->live.len; k++) {
    if (heap->live.items[k] == obj) {
      av_remove(&heap->live, k);
      break;
    }
  }
  const int k = av_strs_index(&heap->named_keys, heap->name.items[av_node_id(obj)]);
  if (k >= 0) {
    av_remove(&heap->named_keys, k);
    av_remove(&heap->named_nodes, k);
  }
  av_exit(heap->t);
}

// Take one reference away. At 0 the object is garbage: free it now.
static void release(Heap *heap, AvNode *obj) {
  if (obj == NULL) {
    return;
  }
  heap->count.items[av_node_id(obj)]--;
  av_node_note(obj, av_format("rc=%d", heap->count.items[av_node_id(obj)]));
  if (heap->count.items[av_node_id(obj)] == 0) {
    free_object(heap, obj);
  }
}

// variable = obj. Count the new reference before dropping the old one, so that x = x is safe.
static void assign(Heap *heap, const char *variable, AvNode *obj) {
  if (!av_strs_contains(&heap->order, variable)) {
    av_push(&heap->order, variable);
    av_push(&heap->variables, NULL);
  }
  const int k = av_strs_index(&heap->order, variable);
  AvNode *old = heap->variables.items[k];
  retain(heap, obj);
  heap->variables.items[k] = obj;
  av_nodes_pointer(heap->objects, variable, obj);
  release(heap, old);
}

// holder.field = obj. A weak reference is stored without counting it.
static void store(Heap *heap, AvNode *holder, const char *field, AvNode *obj, bool weak) {
  AvStrs *fields = &heap->fields.items[av_node_id(holder)];
  if (!av_strs_contains(fields, field)) {
    av_push(fields, field);
  }
  AvNode *old = av_node_child(holder, field);
  AvStrs *weak_fields = &heap->weak.items[av_node_id(holder)];
  const bool was_weak = av_strs_contains(weak_fields, field);
  if (weak) {
    if (!was_weak) av_push(weak_fields, field);
  } else {
    const int k = av_strs_index(weak_fields, field);
    if (k >= 0) av_remove(weak_fields, k);
    retain(heap, obj);
  }
  av_node_set_child(holder, field, obj);
  if (!was_weak) {
    release(heap, old);
  }
}

// Objects still allocated that no variable can reach: a cycle keeps their counts up.
static NodeList leaked(const Heap *heap) {
  bool *reached = AV_NEW(bool, heap->count.len);
  NodeList pending = {0};
  for (int k = 0; k < heap->order.len; k++) {
    AvNode *obj = heap->variables.items[k];
    if (obj != NULL) {
      av_push(&pending, obj);
    }
  }
  while (pending.len > 0) {
    AvNode *obj = av_pop(&pending);
    if (reached[av_node_id(obj)]) {
      continue;
    }
    reached[av_node_id(obj)] = true;
    const AvStrs *fields = &heap->fields.items[av_node_id(obj)];
    for (int f = 0; f < fields->len; f++) {
      AvNode *target = av_node_child(obj, fields->items[f]);
      if (target != NULL) {
        av_push(&pending, target);
      }
    }
  }
  NodeList lost = {0};
  for (int k = 0; k < heap->live.len; k++) {
    AvNode *obj = heap->live.items[k];
    if (!reached[av_node_id(obj)]) {
      av_push(&lost, obj);
    }
  }
  return lost;
}

static AvNode *named(const Heap *heap, const char *name) {
  const int k = av_strs_index(&heap->named_keys, name);
  if (k < 0) av_fail("there is no object named %s", name);
  return heap->named_nodes.items[k];
}

static AvNode *variable(const Heap *heap, const char *name) {
  const int k = av_strs_index(&heap->order, name);
  return k < 0 ? NULL : heap->variables.items[k];
}

// Carry out one step of the program.
static void execute(Heap *heap, const AvJson *step) {
  const char *op = av_at_str(step, 0);
  if (strcmp(op, "new") == 0) {  // variable = new Name
    AvNode *obj = allocate(heap, av_at_str(step, 2));
    assign(heap, av_at_str(step, 1), obj);
  } else if (strcmp(op, "new_field") == 0) {  // Holder.field = new Name
    AvNode *holder = named(heap, av_at_str(step, 1));
    AvNode *obj = allocate(heap, av_at_str(step, 3));
    store(heap, holder, av_at_str(step, 2), obj, false);
  } else if (strcmp(op, "copy") == 0) {  // variable = other variable
    assign(heap, av_at_str(step, 1), variable(heap, av_at_str(step, 2)));
  } else if (strcmp(op, "drop") == 0) {  // variable = null
    assign(heap, av_at_str(step, 1), NULL);
  } else if (strcmp(op, "store") == 0 || strcmp(op, "weak") == 0) {  // Holder.field = Target or null
    AvNode *target = av_is_null(av_at(step, 3)) ? NULL : named(heap, av_at_str(step, 3));
    store(heap, named(heap, av_at_str(step, 1)), av_at_str(step, 2), target, strcmp(op, "weak") == 0);
  }
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "rejected", "Leaked");
  Heap *heap = new_heap(t);
  const AvJson *program = av_get(input, "program");
  for (int k = 0; k < av_len(program); k++) {
    execute(heap, av_at(program, k));
  }
  const NodeList lost = leaked(heap);
  for (int k = 0; k < lost.len; k++) {
    av_node_mark(lost.items[k], "rejected");
  }
  if (lost.len > 0) {
    const char *names = "";
    for (int k = 0; k < lost.len; k++) {
      names = av_format("%s%s%s", names, names[0] == '\0' ? "" : ", ", heap->name.items[av_node_id(lost.items[k])]);
    }
    av_notef(t, "No variable reaches %s, yet their counts are not 0: a cycle among them holds them up, so they are never freed",
             names);
  }
  av_set(t, "leaked", av_int(lost.len));
}

ALGOVIZ_TOPIC("systems/reference-counting", run);
