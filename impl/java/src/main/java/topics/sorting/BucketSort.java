// Bucket sort: scatter the values into buckets that each cover part of the range, then sort each bucket.
package topics.sorting;

import algoviz.Json;
import algoviz.TracedArray;
import algoviz.TracedBuckets;
import algoviz.Tracer;

public final class BucketSort {
    private BucketSort() {}

    /** Sort a, whose values must all be integers in 0..limit-1, using `count` buckets of equal width. */
    public static void sort(TracedArray a, Tracer t, int count, int limit) {
        int n = a.size();
        TracedBuckets buckets = t.buckets("buckets", count);

        t.note("Scatter: each value goes into the bucket that covers its part of the range");
        for (int i = 0; i < n; i++) {
            int v = a.get(i);
            int b = v * count / limit;
            t.set("bucket", "floor(" + v + " * " + count + " / " + limit + ") = " + b);
            buckets.put(b, v);
        }

        t.note("Gather: empty the buckets in order into the array, and sort each one's stretch by insertion");
        int start = 0; // where the current bucket's values begin in the array
        for (int b = 0; b < count; b++) {
            int size = buckets.size(b);
            if (size == 0) {
                continue;
            }
            int end = start + size - 1;
            a.range("bucket", start, end);
            for (int i = start; i <= end; i++) {
                int v = buckets.peekKey(b, 0);
                buckets.remove(b, 0);
                a.set(i, v);
            }
            insertionSort(a, start, end);
            for (int i = start; i <= end; i++) {
                a.mark(i, "done");
            }
            start = end + 1;
        }
        if (n > 0) {
            a.range("bucket", 0, -1);
        }
    }

    /** Sort a[lo..hi]: let each value in turn sink leftwards past the larger ones before it. */
    public static void insertionSort(TracedArray a, int lo, int hi) {
        for (int i = lo + 1; i <= hi; i++) {
            int j = i;
            while (j > lo && a.less(j, j - 1)) {
                a.swap(j, j - 1);
                j--;
            }
        }
    }

    public static void run(Json input, Tracer t) {
        sort(t.array("a", input.get("values")), t, input.get("buckets").asInt(), input.get("limit").asInt());
    }
}
