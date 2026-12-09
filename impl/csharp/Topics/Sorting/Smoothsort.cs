// Smoothsort: heapsort over a row of Leonardo heaps; an input already in order takes only O(n).
using System.Text.Json;
using Algoviz;

namespace Topics.Sorting;

public static class Smoothsort
{
    /// <summary>Leonardo numbers: L(0) = L(1) = 1, L(k) = L(k-1) + L(k-2) + 1. A heap of order k holds L(k) values.</summary>
    public static readonly int[] Leonardo = LeonardoNumbers();

    private static int[] LeonardoNumbers()
    {
        List<int> l = [1, 1];
        while (l[^1] < 1 << 30)
        {
            l.Add(l[^1] + l[^2] + 1);
        }
        return [.. l];
    }

    public static void Sort(TracedArray a, Tracer t)
    {
        int n = a.Length;
        // The array is a row of heaps, left to right, of strictly decreasing orders (except that the
        // last two may be orders 1 and 0). A heap of order k >= 2 is its root, at its right end, over a
        // heap of order k-1 (on the left) and a heap of order k-2 (just before the root).
        List<int> orders = [];
        Ranges shown = new();
        t.Note("Grow: add each value as a new heap, or as the root over the last two heaps");
        for (int end = 0; end < n; end++)
        {
            if (orders.Count >= 2 && orders[^2] == orders[^1] + 1)
            {
                int k = orders[^1];
                orders.RemoveAt(orders.Count - 1);
                orders[^1] = k + 2; // the two last heaps and the new value make one heap
            }
            else if (orders.Count >= 1 && orders[^1] == 1)
            {
                orders.Add(0);
            }
            else
            {
                orders.Add(1);
            }
            shown.Update(a, orders, end);
            Rectify(a, orders, orders.Count - 1, end);
        }
        t.Note("Shrink: the largest root is at the end; take it off and expose its two subheaps");
        for (int end = n - 1; end >= 0; end--)
        {
            int k = orders[^1];
            orders.RemoveAt(orders.Count - 1);
            a.Mark(end, "done");
            if (k >= 2)
            {
                orders.Add(k - 1);
                orders.Add(k - 2);
                shown.Update(a, orders, end - 1);
                Rectify(a, orders, orders.Count - 2, end - 1 - Leonardo[k - 2]);
                Rectify(a, orders, orders.Count - 1, end - 1);
            }
            else
            {
                shown.Update(a, orders, end - 1);
            }
        }
    }

    /// <summary>
    /// Heap h (root at `root`) has a new root. Move it left along the roots until the roots
    /// increase from left to right, then let it sink into the heap where it stops.
    /// </summary>
    private static void Rectify(TracedArray a, List<int> orders, int h, int root)
    {
        while (h > 0)
        {
            int previous = root - Leonardo[orders[h]]; // the root of the heap to the left
            int k = orders[h];
            int largest = root; // the largest of this root and its two children
            if (k >= 2)
            {
                int right = root - 1;
                int left = right - Leonardo[k - 2];
                if (a.Less(largest, left))
                {
                    largest = left;
                }
                if (a.Less(largest, right))
                {
                    largest = right;
                }
            }
            if (!a.Less(largest, previous))
            {
                break;
            }
            a.Swap(previous, root);
            root = previous;
            h--;
        }
        SiftDown(a, root, orders[h]);
    }

    /// <summary>Let a[root] sink into its heap of order k until neither child is larger.</summary>
    private static void SiftDown(TracedArray a, int root, int k)
    {
        while (k >= 2)
        {
            int right = root - 1;
            int left = right - Leonardo[k - 2];
            int child = left;
            int childOrder = k - 1;
            if (a.Less(left, right))
            {
                child = right;
                childOrder = k - 2;
            }
            if (!a.Less(root, child))
            {
                break;
            }
            a.Swap(root, child);
            root = child;
            k = childOrder;
        }
    }

    /// <summary>The brackets under the array, one per heap, named by the heap's order: L3 holds 5 values.</summary>
    private sealed class Ranges
    {
        private int[] _lo = Filled();
        private int[] _hi = Filled();

        private static int[] Filled()
        {
            int[] a = new int[Leonardo.Length];
            Array.Fill(a, -1);
            return a;
        }

        /// <summary>Show the heaps `orders` laid out so that the last one ends at `end`. Only changes are recorded.</summary>
        public void Update(TracedArray a, List<int> orders, int end)
        {
            int[] lo = Filled();
            int[] hi = Filled();
            int start = end + 1;
            for (int h = orders.Count - 1; h >= 0; h--)
            {
                int k = orders[h];
                hi[k] = start - 1;
                start -= Leonardo[k];
                lo[k] = start;
            }
            for (int k = 0; k < Leonardo.Length; k++) // first remove the brackets of heaps that are gone
            {
                if (_hi[k] >= 0 && hi[k] < 0)
                {
                    a.Range($"L{k}", 0, -1);
                }
            }
            foreach (int k in orders) // then draw new or moved ones, left to right
            {
                if (lo[k] != _lo[k] || hi[k] != _hi[k])
                {
                    a.Range($"L{k}", lo[k], hi[k]);
                }
            }
            _lo = lo;
            _hi = hi;
        }
    }

    public static void Run(JsonElement input, Tracer t) => Sort(t.Array("a", input.GetProperty("values")), t);
}
