//! Mark and sweep: a garbage collector that first marks every object reachable from the roots,
//! then sweeps the whole heap in address order, putting every object left unmarked on the free list.

use algoviz::prelude::*;

/// Mark an object and push it so that its pointers are traced later. An object that is
/// marked already is not pushed again, which is what stops a cycle. Return 1 if newly marked.
fn push(heap: &TracedGraph, obj: usize, marked: &mut [bool], stack: &mut TracedStack<usize>) -> i64 {
    if marked[obj] {
        return 0;
    }
    marked[obj] = true;
    heap.mark_node(obj, "frontier");
    stack.push(obj);
    1
}

/// Set the mark bit of every object reachable from the roots, depth first with an explicit
/// stack. Nodes 0 to roots - 1 are the roots; the rest are the heap, in address order.
/// Return the number of objects marked.
fn mark(heap: &TracedGraph, roots: usize, marked: &mut [bool], stack: &mut TracedStack<usize>) -> i64 {
    let mut count = 0;
    for root in 0..roots {
        heap.mark_node(root, "pivot");
        for target in heap.neighbors(root) {
            count += push(heap, target, marked, stack);
        }
    }
    while !stack.is_empty() {
        let obj = stack.pop();
        heap.mark_node(obj, "done");
        for target in heap.neighbors(obj) {
            count += push(heap, target, marked, stack);
        }
    }
    count
}

/// Visit every object in address order. A marked object survives and its mark bit is
/// cleared, ready for the next collection; an unmarked one is garbage and goes on the free list.
/// Return the number of objects freed.
fn sweep(heap: &TracedGraph, roots: usize, marked: &mut [bool], free_list: &mut TracedList<usize>) -> i64 {
    let mut freed = 0;
    for obj in roots..heap.size() {
        if marked[obj] {
            marked[obj] = false;
            heap.mark_node(obj, "idle");
        } else {
            heap.mark_node(obj, "rejected");
            free_list.append(obj);
            freed += 1;
        }
    }
    freed
}

/// One full collection. Return the free list: the freed objects in address order.
fn collect(heap: &TracedGraph, roots: usize, t: &Tracer) -> Vec<usize> {
    let mut marked = vec![false; heap.size()];
    let mut stack = t.stack_of::<usize>("mark stack", "heap");
    let mut free_list = t.list_of::<usize>("free list", "heap");
    let live = mark(heap, roots, &mut marked, &mut stack);
    t.set("live", live);
    t.note(format!("Marking is over: {live} objects are reachable. Now sweep the heap from the lowest address"));
    let freed = sweep(heap, roots, &mut marked, &mut free_list);
    t.set("freed", freed);
    free_list.items().to_vec()
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("pivot", "Root");
    t.legend("frontier", "Marked, on the stack");
    t.legend("done", "Marked");
    t.legend("rejected", "Free");
    let heap = t.graph("heap", &input["heap"]);
    collect(&heap, input["roots"].as_usize(), t);
}
