// Batcher's odd-even mergesort: a sorting network. Layer by layer it compares fixed pairs of positions,
// whatever the values are, merging sorted runs of length 1, 2, 4, ... into runs twice as long.
package topics.sorting;

import algoviz.Json;
import algoviz.TracedArray;
import algoviz.Tracer;

public final class BatcherOddEvenMergesort {
    private BatcherOddEvenMergesort() {}

    /** Sort a, whose length must be a power of two. */
    public static void sort(TracedArray a, Tracer t) {
        int n = a.size();
        int stages = 0; // log2(n)
        while ((2 << stages) <= n) {
            stages++;
        }
        t.set("comparators", ((stages * stages - stages + 4) << stages) / 4 - 1); // depends on n alone
        for (int width = 1; width < n; width *= 2) {
            // Merge neighbouring sorted runs of length `width` into sorted runs of length 2 * width.
            for (int gap = width; gap >= 1; gap /= 2) {
                // One layer: every comparator joins positions `gap` apart, and no two share a position,
                // so a circuit could do them all at once.
                if (gap == width) {
                    t.note("Merge runs of " + width + " into runs of " + 2 * width
                            + ": first compare each value with the one " + gap + " further on");
                } else {
                    t.note("Next layer: compare values " + gap + " apart; the first and last " + gap
                            + " of each run of " + 2 * width + " sit it out");
                }
                int block = -1;
                for (int start = gap % width; start < n - gap; start += 2 * gap) {
                    for (int i = 0; i < Math.min(gap, n - start - gap); i++) {
                        int lo = start + i;
                        int hi = start + i + gap;
                        if (lo / (2 * width) == hi / (2 * width)) { // both inside the same pair of runs
                            if (block != lo / (2 * width)) {
                                block = lo / (2 * width);
                                a.range("merge", block * 2 * width, block * 2 * width + 2 * width - 1);
                            }
                            compareExchange(a, lo, hi);
                        }
                    }
                }
            }
        }
        if (n > 1) {
            a.range("merge", 0, -1);
        }
        for (int i = 0; i < n; i++) {
            a.mark(i, "done");
        }
    }

    /** One comparator, for i &lt; j: put the smaller of a[i] and a[j] first. */
    private static void compareExchange(TracedArray a, int i, int j) {
        if (a.less(j, i)) {
            a.swap(i, j);
        }
    }

    public static void run(Json input, Tracer t) {
        sort(t.array("a", input.get("values")), t);
    }
}
