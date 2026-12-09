// Smoothsort: heapsort over a row of Leonardo heaps; an input already in order takes only O(n).
package topics.sorting;

import algoviz.Json;
import algoviz.TracedArray;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;

public final class Smoothsort {
    /** Leonardo numbers: L(0) = L(1) = 1, L(k) = L(k-1) + L(k-2) + 1. A heap of order k holds L(k) values. */
    static final int[] LEONARDO = leonardoNumbers();

    private Smoothsort() {}

    private static int[] leonardoNumbers() {
        List<Integer> l = new ArrayList<>(List.of(1, 1));
        while (l.get(l.size() - 1) < 1 << 30) {
            l.add(l.get(l.size() - 1) + l.get(l.size() - 2) + 1);
        }
        return l.stream().mapToInt(Integer::intValue).toArray();
    }

    public static void sort(TracedArray a, Tracer t) {
        int n = a.size();
        // The array is a row of heaps, left to right, of strictly decreasing orders (except that the
        // last two may be orders 1 and 0). A heap of order k >= 2 is its root, at its right end, over a
        // heap of order k-1 (on the left) and a heap of order k-2 (just before the root).
        List<Integer> orders = new ArrayList<>();
        Ranges shown = new Ranges();
        t.note("Grow: add each value as a new heap, or as the root over the last two heaps");
        for (int end = 0; end < n; end++) {
            int m = orders.size();
            if (m >= 2 && orders.get(m - 2) == orders.get(m - 1) + 1) {
                int k = orders.remove(m - 1);
                orders.set(m - 2, k + 2); // the two last heaps and the new value make one heap
            } else if (m >= 1 && orders.get(m - 1) == 1) {
                orders.add(0);
            } else {
                orders.add(1);
            }
            shown.update(a, orders, end);
            rectify(a, orders, orders.size() - 1, end);
        }
        t.note("Shrink: the largest root is at the end; take it off and expose its two subheaps");
        for (int end = n - 1; end >= 0; end--) {
            int k = orders.remove(orders.size() - 1);
            a.mark(end, "done");
            if (k >= 2) {
                orders.add(k - 1);
                orders.add(k - 2);
                shown.update(a, orders, end - 1);
                rectify(a, orders, orders.size() - 2, end - 1 - LEONARDO[k - 2]);
                rectify(a, orders, orders.size() - 1, end - 1);
            } else {
                shown.update(a, orders, end - 1);
            }
        }
    }

    /**
     * Heap h (root at `root`) has a new root. Move it left along the roots until the roots
     * increase from left to right, then let it sink into the heap where it stops.
     */
    private static void rectify(TracedArray a, List<Integer> orders, int h, int root) {
        while (h > 0) {
            int previous = root - LEONARDO[orders.get(h)]; // the root of the heap to the left
            int k = orders.get(h);
            int largest = root; // the largest of this root and its two children
            if (k >= 2) {
                int right = root - 1;
                int left = right - LEONARDO[k - 2];
                if (a.less(largest, left)) {
                    largest = left;
                }
                if (a.less(largest, right)) {
                    largest = right;
                }
            }
            if (!a.less(largest, previous)) {
                break;
            }
            a.swap(previous, root);
            root = previous;
            h--;
        }
        siftDown(a, root, orders.get(h));
    }

    /** Let a[root] sink into its heap of order k until neither child is larger. */
    private static void siftDown(TracedArray a, int root, int k) {
        while (k >= 2) {
            int right = root - 1;
            int left = right - LEONARDO[k - 2];
            int child = left;
            int childOrder = k - 1;
            if (a.less(left, right)) {
                child = right;
                childOrder = k - 2;
            }
            if (!a.less(root, child)) {
                break;
            }
            a.swap(root, child);
            root = child;
            k = childOrder;
        }
    }

    /** The brackets under the array, one per heap, named by the heap's order: L3 holds 5 values. */
    private static final class Ranges {
        private int[] lo = filled();
        private int[] hi = filled();

        private static int[] filled() {
            int[] a = new int[LEONARDO.length];
            Arrays.fill(a, -1);
            return a;
        }

        /** Show the heaps `orders` laid out so that the last one ends at `end`. Only changes are recorded. */
        void update(TracedArray a, List<Integer> orders, int end) {
            int[] newLo = filled();
            int[] newHi = filled();
            int start = end + 1;
            for (int h = orders.size() - 1; h >= 0; h--) {
                int k = orders.get(h);
                newHi[k] = start - 1;
                start -= LEONARDO[k];
                newLo[k] = start;
            }
            for (int k = 0; k < LEONARDO.length; k++) { // first remove the brackets of heaps that are gone
                if (hi[k] >= 0 && newHi[k] < 0) {
                    a.range("L" + k, 0, -1);
                }
            }
            for (int k : orders) { // then draw new or moved ones, left to right
                if (newLo[k] != lo[k] || newHi[k] != hi[k]) {
                    a.range("L" + k, newLo[k], newHi[k]);
                }
            }
            lo = newLo;
            hi = newHi;
        }
    }

    public static void run(Json input, Tracer t) {
        sort(t.array("a", input.get("values")), t);
    }
}
