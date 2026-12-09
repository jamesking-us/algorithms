// Bogosort: shuffle the values at random until they happen to come out in order.
package topics.sorting;

import algoviz.Json;
import algoviz.Prng;
import algoviz.TracedArray;
import algoviz.Tracer;

public final class Bogosort {
    private Bogosort() {}

    /** Shuffle a until it is sorted, giving up after maxShuffles shuffles. Returns whether it is sorted. */
    public static boolean sort(TracedArray a, Prng prng, Tracer t, int maxShuffles) {
        int shuffles = 0;
        while (!isSorted(a)) {
            if (shuffles == maxShuffles) {
                t.note("Still not sorted after " + maxShuffles + " shuffles: giving up");
                return false;
            }
            shuffle(a, prng);
            shuffles++;
            t.set("shuffles", shuffles);
        }
        for (int i = 0; i < a.size(); i++) {
            a.mark(i, "done");
        }
        return true;
    }

    /** Is every value at most the one after it? Stops at the first pair out of order. */
    private static boolean isSorted(TracedArray a) {
        for (int i = 0; i < a.size() - 1; i++) {
            if (a.less(i + 1, i)) {
                return false;
            }
        }
        return true;
    }

    /** Fisher-Yates, so every order is equally likely: position i swaps with a random position up to i. */
    private static void shuffle(TracedArray a, Prng prng) {
        for (int i = a.size() - 1; i > 0; i--) {
            int j = prng.nextInt(i + 1);
            if (j != i) {
                a.swap(i, j);
            }
        }
    }

    public static void run(Json input, Tracer t) {
        sort(t.array("a", input.get("values")), new Prng(input.get("seed").asLong()), t,
                input.get("max_shuffles").asInt());
    }
}
