// Mark and sweep: a garbage collector that first marks every object reachable from the roots,
// then sweeps the whole heap in address order, putting every object left unmarked on the free list.
package topics.systems;

import algoviz.Json;
import algoviz.TracedGraph;
import algoviz.TracedList;
import algoviz.TracedStack;
import algoviz.Tracer;

public final class MarkAndSweep {
    private MarkAndSweep() {}

    /**
     * Set the mark bit of every object reachable from the roots, depth first with an explicit
     * stack. Nodes 0 to roots - 1 are the roots; the rest are the heap, in address order.
     * Return the number of objects marked.
     */
    public static int mark(TracedGraph heap, int roots, boolean[] marked, TracedStack stack) {
        int count = 0;
        for (int root = 0; root < roots; root++) {
            heap.markNode(root, "pivot");
            for (int target : heap.neighbors(root)) {
                count += push(heap, target, marked, stack);
            }
        }
        while (!stack.isEmpty()) {
            int obj = stack.pop();
            heap.markNode(obj, "done");
            for (int target : heap.neighbors(obj)) {
                count += push(heap, target, marked, stack);
            }
        }
        return count;
    }

    /**
     * Mark an object and push it so that its pointers are traced later. An object that is
     * marked already is not pushed again, which is what stops a cycle. Return 1 if newly marked.
     */
    private static int push(TracedGraph heap, int obj, boolean[] marked, TracedStack stack) {
        if (marked[obj]) {
            return 0;
        }
        marked[obj] = true;
        heap.markNode(obj, "frontier");
        stack.push(obj);
        return 1;
    }

    /**
     * Visit every object in address order. A marked object survives and its mark bit is
     * cleared, ready for the next collection; an unmarked one is garbage and goes on the free list.
     * Return the number of objects freed.
     */
    public static int sweep(TracedGraph heap, int roots, boolean[] marked, TracedList freeList) {
        int freed = 0;
        for (int obj = roots; obj < heap.size(); obj++) {
            if (marked[obj]) {
                marked[obj] = false;
                heap.markNode(obj, "idle");
            } else {
                heap.markNode(obj, "rejected");
                freeList.append(obj);
                freed++;
            }
        }
        return freed;
    }

    /** One full collection. Return the free list: the freed objects in address order. */
    public static int[] collect(TracedGraph heap, int roots, Tracer t) {
        boolean[] marked = new boolean[heap.size()];
        TracedStack stack = t.stack("mark stack", "heap");
        TracedList freeList = t.list("free list", "heap");
        int live = mark(heap, roots, marked, stack);
        t.set("live", live);
        t.note("Marking is over: " + live + " objects are reachable. Now sweep the heap from the lowest address");
        int freed = sweep(heap, roots, marked, freeList);
        t.set("freed", freed);
        return freeList.toArray();
    }

    public static void run(Json input, Tracer t) {
        t.legend("pivot", "Root");
        t.legend("frontier", "Marked, on the stack");
        t.legend("done", "Marked");
        t.legend("rejected", "Free");
        TracedGraph heap = t.graph("heap", input.get("heap"));
        collect(heap, input.get("roots").asInt(), t);
    }
}
