// Fisher-Yates shuffle: put the values in a uniformly random order with one pass of swaps.
package topics.mathematics;

import algoviz.Json;
import algoviz.Prng;
import algoviz.TracedArray;
import algoviz.Tracer;

public final class FisherYatesShuffle {
    private FisherYatesShuffle() {}

    /** Shuffle the array in place so that every ordering is equally likely. */
    public static void shuffle(TracedArray a, Prng prng) {
        for (int i = a.size() - 1; i > 0; i--) {
            a.range("unshuffled part", 0, i);
            int j = prng.nextInt(i + 1); // any position of the unshuffled part, i itself included
            a.pointer("j", j);
            a.swap(i, j);
            a.mark(i, "done");
        }
        a.range("unshuffled part", 0, -1);
        a.pointer("j", -1);
        if (a.size() > 0) {
            a.mark(0, "done"); // the one value left has nowhere else to go
        }
    }

    public static void run(Json input, Tracer t) {
        shuffle(t.array("a", input.get("values")), new Prng(input.get("seed").asLong()));
    }
}
