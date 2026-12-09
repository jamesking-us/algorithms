// Mark and sweep: a garbage collector that first marks every object reachable from the roots,
// then sweeps the whole heap in address order, putting every object left unmarked on the free list.
using System.Text.Json;
using Algoviz;

namespace Topics.Systems;

public static class MarkAndSweep
{
    /// <summary>Set the mark bit of every object reachable from the roots, depth first with an explicit
    /// stack. Nodes 0 to roots - 1 are the roots; the rest are the heap, in address order.
    /// Return the number of objects marked.</summary>
    public static int Mark(TracedGraph heap, int roots, bool[] marked, TracedStack stack)
    {
        int count = 0;
        for (int root = 0; root < roots; root++)
        {
            heap.MarkNode(root, "pivot");
            foreach (int target in heap.Neighbors(root))
            {
                count += Push(heap, target, marked, stack);
            }
        }
        while (!stack.IsEmpty)
        {
            int obj = stack.Pop();
            heap.MarkNode(obj, "done");
            foreach (int target in heap.Neighbors(obj))
            {
                count += Push(heap, target, marked, stack);
            }
        }
        return count;
    }

    /// <summary>Mark an object and push it so that its pointers are traced later. An object that is
    /// marked already is not pushed again, which is what stops a cycle. Return 1 if newly marked.</summary>
    private static int Push(TracedGraph heap, int obj, bool[] marked, TracedStack stack)
    {
        if (marked[obj])
        {
            return 0;
        }
        marked[obj] = true;
        heap.MarkNode(obj, "frontier");
        stack.Push(obj);
        return 1;
    }

    /// <summary>Visit every object in address order. A marked object survives and its mark bit is
    /// cleared, ready for the next collection; an unmarked one is garbage and goes on the free list.
    /// Return the number of objects freed.</summary>
    public static int Sweep(TracedGraph heap, int roots, bool[] marked, TracedList freeList)
    {
        int freed = 0;
        for (int obj = roots; obj < heap.Size; obj++)
        {
            if (marked[obj])
            {
                marked[obj] = false;
                heap.MarkNode(obj, "idle");
            }
            else
            {
                heap.MarkNode(obj, "rejected");
                freeList.Append(obj);
                freed++;
            }
        }
        return freed;
    }

    /// <summary>One full collection. Return the free list: the freed objects in address order.</summary>
    public static int[] Collect(TracedGraph heap, int roots, Tracer t)
    {
        bool[] marked = new bool[heap.Size];
        TracedStack stack = t.Stack("mark stack", of: "heap");
        TracedList freeList = t.List("free list", of: "heap");
        int live = Mark(heap, roots, marked, stack);
        t.Set("live", live);
        t.Note($"Marking is over: {live} objects are reachable. Now sweep the heap from the lowest address");
        int freed = Sweep(heap, roots, marked, freeList);
        t.Set("freed", freed);
        return freeList.ToArray();
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("pivot", "Root");
        t.Legend("frontier", "Marked, on the stack");
        t.Legend("done", "Marked");
        t.Legend("rejected", "Free");
        TracedGraph heap = t.Graph("heap", input.GetProperty("heap"));
        Collect(heap, input.GetProperty("roots").GetInt32(), t);
    }
}
