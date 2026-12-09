// MSD radix sort in base 10: split the values by leading digit, then sort each group by the next digit.
package topics.sorting;

import algoviz.Json;
import algoviz.TracedArray;
import algoviz.Tracer;

public final class MsdRadixSort {
    private static final int BASE = 10;

    private MsdRadixSort() {}

    /** Sort a, whose values are integers in 0..largest. Shorter values have leading zeros. */
    public static void sort(TracedArray a, Tracer t, int largest) {
        TracedArray count = t.array("count", new int[BASE]);
        TracedArray aux = t.array("aux", new int[a.size()]);
        int place = 1; // the place value of the leading digit of the largest value
        while (place <= largest / BASE) {
            place *= BASE;
        }
        sort(a, count, aux, t, 0, a.size() - 1, place);
        a.range("group", 0, -1);
    }

    /** Sort a[lo..hi], whose values agree on every digit above `place`. */
    private static void sort(TracedArray a, TracedArray count, TracedArray aux, Tracer t, int lo, int hi, int place) {
        if (lo > hi) {
            return;
        }
        a.range("group", lo, hi);
        if (lo == hi || place == 0) { // one value, or no digits left to tell them apart
            for (int i = lo; i <= hi; i++) {
                a.mark(i, "done");
            }
            return;
        }
        t.enter("sort", "lo", lo, "hi", hi, "place", place);
        for (int i = lo; i <= hi; i++) { // count how many values have each digit
            int d = a.get(i) / place % BASE;
            int seen = count.get(d);
            count.set(d, seen + 1);
        }
        int[] start = new int[BASE + 1]; // where each digit's block starts, counted from lo; start[BASE] is the end
        for (int d = 0; d < BASE; d++) { // turn each count into the position where that digit's block starts
            int occurrences = count.get(d);
            if (occurrences > 0) {
                count.set(d, start[d]);
            }
            start[d + 1] = start[d] + occurrences;
        }
        for (int i = lo; i <= hi; i++) { // place each value at the next free position of its digit's block
            int v = a.get(i);
            int d = v / place % BASE;
            int position = count.get(d);
            aux.set(lo + position, v);
            count.set(d, position + 1);
        }
        for (int i = lo; i <= hi; i++) { // copy back
            int v = aux.get(i);
            a.set(i, v);
        }
        for (int d = 0; d < BASE; d++) { // clear the counts for the next call
            if (start[d + 1] > start[d]) {
                count.set(d, 0);
            }
        }
        for (int d = 0; d < BASE; d++) { // each block agrees on one more digit: sort it by the next one
            sort(a, count, aux, t, lo + start[d], lo + start[d + 1] - 1, place / BASE);
        }
        t.exit();
    }

    public static void run(Json input, Tracer t) {
        int largest = 0;
        for (int value : input.get("values").asIntArray()) {
            largest = Math.max(largest, value);
        }
        sort(t.array("a", input.get("values")), t, largest);
    }
}
