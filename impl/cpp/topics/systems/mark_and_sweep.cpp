// Mark and sweep: a garbage collector that first marks every object reachable from the roots,
// then sweeps the whole heap in address order, putting every object left unmarked on the free list.
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// Mark an object and push it so that its pointers are traced later. An object that is
// marked already is not pushed again, which is what stops a cycle. Return 1 if newly marked.
int push(TracedGraph& heap, int obj, std::vector<bool>& marked, TracedStack& stack) {
  if (marked[obj]) {
    return 0;
  }
  marked[obj] = true;
  heap.mark_node(obj, "frontier");
  stack.push(obj);
  return 1;
}

// Set the mark bit of every object reachable from the roots, depth first with an explicit
// stack. Nodes 0 to roots - 1 are the roots; the rest are the heap, in address order.
// Return the number of objects marked.
int mark(TracedGraph& heap, int roots, std::vector<bool>& marked, TracedStack& stack) {
  int count = 0;
  for (int root = 0; root < roots; root++) {
    heap.mark_node(root, "pivot");
    for (int target : heap.neighbors(root)) {
      count += push(heap, target, marked, stack);
    }
  }
  while (!stack.empty()) {
    int obj = stack.pop();
    heap.mark_node(obj, "done");
    for (int target : heap.neighbors(obj)) {
      count += push(heap, target, marked, stack);
    }
  }
  return count;
}

// Visit every object in address order. A marked object survives and its mark bit is
// cleared, ready for the next collection; an unmarked one is garbage and goes on the free list.
// Return the number of objects freed.
int sweep(TracedGraph& heap, int roots, std::vector<bool>& marked, TracedList& free_list) {
  int freed = 0;
  for (int obj = roots; obj < heap.size(); obj++) {
    if (marked[obj]) {
      marked[obj] = false;
      heap.mark_node(obj, "idle");
    } else {
      heap.mark_node(obj, "rejected");
      free_list.append(obj);
      freed++;
    }
  }
  return freed;
}

// One full collection. Return the free list: the freed objects in address order.
std::vector<int> collect(TracedGraph& heap, int roots, Tracer& t) {
  std::vector<bool> marked(static_cast<std::size_t>(heap.size()), false);
  TracedStack stack = t.stack("mark stack", "heap");
  TracedList free_list = t.list("free list", "heap");
  int live = mark(heap, roots, marked, stack);
  t.set("live", live);
  t.note("Marking is over: " + std::to_string(live) + " objects are reachable. Now sweep the heap from the lowest address");
  int freed = sweep(heap, roots, marked, free_list);
  t.set("freed", freed);
  return free_list.to_vector();
}

void run(const Json& input, Tracer& t) {
  t.legend("pivot", "Root");
  t.legend("frontier", "Marked, on the stack");
  t.legend("done", "Marked");
  t.legend("rejected", "Free");
  TracedGraph heap = t.graph("heap", input["heap"]);
  collect(heap, static_cast<int>(input["roots"].as_int()), t);
}

ALGOVIZ_TOPIC("systems/mark-and-sweep", run)

}  // namespace
