// Clock page replacement: the frames form a circle with a hand. Each frame has a reference bit
// that a use sets; to find a victim the hand sweeps round, clearing set bits, and evicts the first
// page whose bit is already clear.
package topics.systems;

import algoviz.Json;
import algoviz.TracedArray;
import algoviz.TracedText;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class ClockPageReplacement {
    private ClockPageReplacement() {}

    /** The faults LRU takes on the same references, for comparison. Untraced. */
    public static int lruFaults(List<Integer> references, int frameCount) {
        List<Integer> recent = new ArrayList<>(); // least recently used first
        int faults = 0;
        for (int page : references) {
            if (!recent.remove(Integer.valueOf(page))) {
                faults++;
                if (recent.size() == frameCount) {
                    recent.remove(0);
                }
            }
            recent.add(page);
        }
        return faults;
    }

    /**
     * Serve every reference with the clock policy. Pages are numbered 0 to 9, so the
     * references can be shown as a string of digits. Return the number of faults.
     */
    public static int clock(List<Integer> references, int frameCount, Tracer t) {
        StringBuilder digits = new StringBuilder();
        for (int page : references) {
            digits.append(page);
        }
        TracedText trace = t.text("references", digits.toString());
        TracedArray frames = t.array("frames", new int[frameCount]);
        TracedArray bits = t.array("reference bits", new int[frameCount]);
        frames.extent(0, frameCount); // every frame starts empty
        bits.extent(0, frameCount);
        int hand = 0;
        int loaded = 0;
        int faults = 0;
        frames.pointer("hand", hand);
        bits.pointer("hand", hand);
        for (int now = 0; now < references.size(); now++) {
            trace.pointer("now", now);
            int page = trace.get(now) - '0';
            int frame = -1;
            for (int f = 0; f < loaded; f++) {
                if (frames.peek(f) == page) {
                    frame = f;
                    break;
                }
            }
            if (frame >= 0) {
                bits.set(frame, 1); // a hit only sets the bit: no list to reorder, unlike LRU
                trace.mark(now, "target");
                continue;
            }

            faults++;
            t.set("faults", faults);
            trace.mark(now, "frontier");
            if (loaded < frameCount) {
                loaded++; // an empty frame is still free: the hand is on it
            } else {
                while (bits.get(hand) == 1) {
                    bits.set(hand, 0); // a second chance: clear the bit and move on
                    hand = (hand + 1) % frameCount;
                    frames.pointer("hand", hand);
                    bits.pointer("hand", hand);
                }
                t.note("Evict page " + frames.peek(hand) + ": its reference bit is clear");
            }
            frames.set(hand, page);
            bits.set(hand, 1);
            hand = (hand + 1) % frameCount;
            frames.pointer("hand", hand);
            bits.pointer("hand", hand);
        }
        trace.pointer("now", -1);
        return faults;
    }

    public static void run(Json input, Tracer t) {
        List<Integer> references = new ArrayList<>();
        for (Json page : input.get("references").asList()) {
            references.add(page.asInt());
        }
        int frameCount = input.get("frames").asInt();
        t.set("LRU faults", lruFaults(references, frameCount));
        clock(references, frameCount, t);
    }
}
