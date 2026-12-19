// Mark and sweep: a garbage collector that first marks every object reachable from the roots,
// then sweeps the whole heap in address order, putting every object left unmarked on the free list.
#include "algoviz/topic.h"

// Mark an object and push it so that its pointers are traced later. An object that is
// marked already is not pushed again, which is what stops a cycle. Return 1 if newly marked.
static int push(AvGraph *heap, int obj, bool *marked, AvStack *stack) {
  if (marked[obj]) {
    return 0;
  }
  marked[obj] = true;
  av_graph_mark_node(heap, obj, "frontier");
  av_stack_push(stack, obj);
  return 1;
}

// Set the mark bit of every object reachable from the roots, depth first with an explicit
// stack. Nodes 0 to roots - 1 are the roots; the rest are the heap, in address order.
// Return the number of objects marked.
static int mark(AvGraph *heap, int roots, bool *marked, AvStack *stack) {
  int count = 0;
  for (int root = 0; root < roots; root++) {
    av_graph_mark_node(heap, root, "pivot");
    for (int k = 0; k < av_graph_degree(heap, root); k++) {
      const int target = av_graph_neighbor(heap, root, k);
      count += push(heap, target, marked, stack);
    }
  }
  while (!av_stack_empty(stack)) {
    const int obj = av_stack_pop(stack);
    av_graph_mark_node(heap, obj, "done");
    for (int k = 0; k < av_graph_degree(heap, obj); k++) {
      const int target = av_graph_neighbor(heap, obj, k);
      count += push(heap, target, marked, stack);
    }
  }
  return count;
}

// Visit every object in address order. A marked object survives and its mark bit is
// cleared, ready for the next collection; an unmarked one is garbage and goes on the free list.
// Return the number of objects freed.
static int sweep(AvGraph *heap, int roots, bool *marked, AvList *free_list) {
  int freed = 0;
  for (int obj = roots; obj < av_graph_size(heap); obj++) {
    if (marked[obj]) {
      marked[obj] = false;
      av_graph_mark_node(heap, obj, "idle");
    } else {
      av_graph_mark_node(heap, obj, "rejected");
      av_list_append(free_list, obj);
      freed++;
    }
  }
  return freed;
}

// One full collection. Return the free list: the freed objects in address order.
static AvList *collect(AvGraph *heap, int roots, AvTracer *t) {
  bool *marked = AV_NEW(bool, av_graph_size(heap));
  AvStack *stack = av_stack(t, "mark stack", "heap");
  AvList *free_list = av_list(t, "free list", "heap");
  const int live = mark(heap, roots, marked, stack);
  av_set(t, "live", av_int(live));
  av_notef(t, "Marking is over: %d objects are reachable. Now sweep the heap from the lowest address", live);
  const int freed = sweep(heap, roots, marked, free_list);
  av_set(t, "freed", av_int(freed));
  return free_list;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "pivot", "Root");
  av_legend(t, "frontier", "Marked, on the stack");
  av_legend(t, "done", "Marked");
  av_legend(t, "rejected", "Free");
  AvGraph *heap = av_graph(t, "heap", av_get(input, "heap"), NULL);
  collect(heap, (int)av_get_int(input, "roots"), t);
}

ALGOVIZ_TOPIC("systems/mark-and-sweep", run);
