// Reservoir sampling: keep a fair random sample of k items from a stream whose length is not known in advance.
package topics.mathematics;

import algoviz.Json;
import algoviz.Prng;
import algoviz.TracedArray;
import algoviz.Tracer;
import java.util.Arrays;

public final class ReservoirSampling {
    private ReservoirSampling() {}

    /** Return k items of the stream, read once from front to back, every item equally likely to be among them. */
    public static int[] reservoirSample(TracedArray stream, int k, Prng prng, Tracer t) {
        TracedArray reservoir = t.array("reservoir", new int[k]);
        int[] keptFrom = new int[k]; // where in the stream each kept item came from, to colour the picture
        Arrays.fill(keptFrom, -1);
        for (int i = 0; i < stream.size(); i++) {
            stream.pointer("item", i);
            int item = stream.get(i);
            int slot;
            if (i < k) {
                slot = i; // the first k items fill the reservoir
            } else {
                slot = prng.nextInt(i + 1); // one of i + 1 positions: k of them are in the reservoir
                t.set("random position", slot);
            }
            if (slot < k) {
                if (keptFrom[slot] >= 0) {
                    stream.mark(keptFrom[slot], "rejected"); // the item that was there leaves the sample
                }
                reservoir.set(slot, item);
                keptFrom[slot] = i;
                stream.mark(i, "path");
            } else {
                stream.mark(i, "rejected");
            }
        }
        stream.pointer("item", -1);
        return Arrays.copyOf(reservoir.toArray(), Math.min(k, stream.size()));
    }

    public static void run(Json input, Tracer t) {
        reservoirSample(t.array("stream", input.get("stream")), input.get("k").asInt(),
                new Prng(input.get("seed").asLong()), t);
    }
}
