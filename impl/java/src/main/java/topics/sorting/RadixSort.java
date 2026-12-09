// LSD radix sort in base 10: a stable counting sort on each digit, least significant first.
package topics.sorting;

import algoviz.Json;
import algoviz.TracedArray;
import algoviz.Tracer;

public final class RadixSort {
    private static final int BASE = 10;

    private RadixSort() {}

    /** Sort a, whose values must all be integers in 0..largest. */
    public static void sort(TracedArray a, Tracer t, int largest) {
        TracedArray count = t.array("count", new int[BASE]);
        TracedArray output = t.array("output", new int[a.size()]);
        int place = 1; // 1 selects the ones digit, 10 the tens, 100 the hundreds, ...
        while (place <= largest) {
            t.set("place", place);
            sortByDigit(a, count, output, place);
            place *= BASE;
        }
        for (int i = 0; i < a.size(); i++) {
            a.mark(i, "done");
        }
    }

    /** Reorder a by one decimal digit, keeping values with the same digit in their current order. */
    private static void sortByDigit(TracedArray a, TracedArray count, TracedArray output, int place) {
        int n = a.size();
        for (int i = 0; i < n; i++) { // count how many values have each digit
            int d = a.get(i) / place % BASE;
            count.set(d, count.get(d) + 1);
        }
        int start = 0;
        for (int d = 0; d < BASE; d++) { // turn each count into the position where that digit's block starts
            int occurrences = count.get(d);
            count.set(d, start);
            start += occurrences;
        }
        for (int i = 0; i < n; i++) { // place each value at the next free position of its digit's block
            int v = a.get(i);
            int d = v / place % BASE;
            int position = count.get(d);
            output.set(position, v);
            output.mark(position, "visited");
            count.set(d, position + 1);
        }
        for (int i = 0; i < n; i++) { // copy back
            a.set(i, output.get(i));
            output.mark(i, "idle");
        }
        for (int d = 0; d < BASE; d++) { // clear the counts for the next digit
            count.set(d, 0);
        }
    }

    public static void run(Json input, Tracer t) {
        int largest = 0;
        for (int value : input.get("values").asIntArray()) {
            largest = Math.max(largest, value);
        }
        sort(t.array("a", input.get("values")), t, largest);
    }
}
