"""Mark and sweep: a garbage collector that first marks every object reachable from the roots,
then sweeps the whole heap in address order, putting every object left unmarked on the free list."""

from algoviz import Tracer
from algoviz.tracer import TracedGraph, TracedList, TracedStack


def mark(heap: TracedGraph, roots: int, marked: list[bool], stack: TracedStack) -> int:
    """Set the mark bit of every object reachable from the roots, depth first with an explicit
    stack. Nodes 0 to roots - 1 are the roots; the rest are the heap, in address order.
    Return the number of objects marked."""
    count = 0
    for root in range(roots):
        heap.mark_node(root, "pivot")
        for target in heap.neighbors(root):
            count += push(heap, target, marked, stack)
    while not stack.empty():
        obj = stack.pop()
        heap.mark_node(obj, "done")
        for target in heap.neighbors(obj):
            count += push(heap, target, marked, stack)
    return count


def push(heap: TracedGraph, obj: int, marked: list[bool], stack: TracedStack) -> int:
    """Mark an object and push it so that its pointers are traced later. An object that is
    marked already is not pushed again, which is what stops a cycle. Return 1 if newly marked."""
    if marked[obj]:
        return 0
    marked[obj] = True
    heap.mark_node(obj, "frontier")
    stack.push(obj)
    return 1


def sweep(heap: TracedGraph, roots: int, marked: list[bool], free_list: TracedList) -> int:
    """Visit every object in address order. A marked object survives and its mark bit is
    cleared, ready for the next collection; an unmarked one is garbage and goes on the free list.
    Return the number of objects freed."""
    freed = 0
    for obj in range(roots, heap.size()):
        if marked[obj]:
            marked[obj] = False
            heap.mark_node(obj, "idle")
        else:
            heap.mark_node(obj, "rejected")
            free_list.append(obj)
            freed += 1
    return freed


def collect(heap: TracedGraph, roots: int, t: Tracer) -> list[int]:
    """One full collection. Return the free list: the freed objects in address order."""
    marked = [False] * heap.size()
    stack = t.stack("mark stack", of="heap")
    free_list = t.list("free list", of="heap")
    live = mark(heap, roots, marked, stack)
    t.set("live", live)
    t.note(f"Marking is over: {live} objects are reachable. Now sweep the heap from the lowest address")
    freed = sweep(heap, roots, marked, free_list)
    t.set("freed", freed)
    return free_list.to_list()


def run(input: dict, t: Tracer) -> None:
    t.legend("pivot", "Root")
    t.legend("frontier", "Marked, on the stack")
    t.legend("done", "Marked")
    t.legend("rejected", "Free")
    heap = t.graph("heap", input["heap"])
    collect(heap, input["roots"], t)
