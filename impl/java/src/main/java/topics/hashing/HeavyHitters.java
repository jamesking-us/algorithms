// Heavy hitters: find the items that make up a large share of a stream with k counters, whatever
// the number of different items. Misra-Gries decrements every counter when a new item finds none
// free; Space-Saving instead hands the smallest counter to the newcomer. Misra-Gries keeps every item seen
// more than n / (k + 1) times, and Space-Saving every item seen more than n / k times. A Count-Min sketch
// of the same size is computed for comparison.
package topics.hashing;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.TracedSymbolQueue;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;

public final class HeavyHitters {
    private HeavyHitters() {}

    private static final int ITEM = 0, COUNT = 1, OVER = 2; // the columns of the counter tables
    private static final long PRIME = 2147483647L; // 2^31 - 1, for the Count-Min comparison: the hashing of hashing/count-min-sketch
    private static final long[] A = {742938285L, 950706376L};
    private static final long[] B = {11L, 23L};

    private static List<String> slotNames(int k) {
        List<String> names = new ArrayList<>();
        for (int slot = 0; slot < k; slot++) names.add(String.valueOf(slot + 1));
        return names;
    }

    /** k counters, each holding an item and a count that is never more than the item's true count. */
    public static final class MisraGries {
        private final Tracer t;
        private final TracedGrid table;
        private final String[] items; // "" is a free counter
        private final int[] counts;
        int rounds = 0; // how often every counter was decremented: the most any count is too low

        public MisraGries(int k, Tracer t) {
            this.t = t;
            this.table = t.table("Misra-Gries", slotNames(k), List.of("item", "count"));
            this.items = new String[k];
            Arrays.fill(items, "");
            this.counts = new int[k];
        }

        public void add(String item) {
            for (int slot = 0; slot < items.length; slot++) {
                if (items[slot].equals(item)) {
                    counts[slot]++;
                    table.set(slot, COUNT, counts[slot]);
                    return;
                }
            }
            for (int slot = 0; slot < items.length; slot++) {
                if (items[slot].isEmpty()) {
                    items[slot] = item;
                    counts[slot] = 1;
                    table.setText(slot, ITEM, item);
                    table.set(slot, COUNT, 1);
                    return;
                }
            }
            // No counter for it and none free: the item and one occurrence of every counted item cancel out.
            rounds++;
            t.set("decrement rounds", rounds);
            for (int slot = 0; slot < items.length; slot++) {
                counts[slot]--;
                if (counts[slot] == 0) {
                    items[slot] = "";
                    table.clear(slot, ITEM);
                    table.clear(slot, COUNT);
                } else {
                    table.set(slot, COUNT, counts[slot]);
                }
            }
        }

        public int estimate(String item) {
            for (int slot = 0; slot < items.length; slot++) {
                if (items[slot].equals(item)) return counts[slot];
            }
            return 0;
        }
    }

    /** k counters that are never too low: a newcomer takes over the smallest counter and its count. */
    public static final class SpaceSaving {
        private final TracedGrid table;
        private final String[] items;
        private final int[] counts;
        private final int[] over; // how much of the count may belong to the items that held the counter before

        public SpaceSaving(int k, Tracer t) {
            this.table = t.table("Space-Saving", slotNames(k), List.of("item", "count", "over"));
            this.items = new String[k];
            Arrays.fill(items, "");
            this.counts = new int[k];
            this.over = new int[k];
        }

        public void add(String item) {
            for (int slot = 0; slot < items.length; slot++) {
                if (items[slot].equals(item)) {
                    counts[slot]++;
                    table.set(slot, COUNT, counts[slot]);
                    return;
                }
            }
            for (int slot = 0; slot < items.length; slot++) {
                if (items[slot].isEmpty()) {
                    items[slot] = item;
                    counts[slot] = 1;
                    table.setText(slot, ITEM, item);
                    table.set(slot, COUNT, 1);
                    table.set(slot, OVER, 0);
                    return;
                }
            }
            int smallest = 0;
            for (int slot = 1; slot < items.length; slot++) {
                if (counts[slot] < counts[smallest]) smallest = slot;
            }
            // The newcomer may have been seen before, up to that many times, while it held no counter.
            items[smallest] = item;
            over[smallest] = counts[smallest];
            counts[smallest]++;
            table.setText(smallest, ITEM, item);
            table.set(smallest, COUNT, counts[smallest]);
            table.set(smallest, OVER, over[smallest]);
        }

        /** The item's count, or -1 if it holds no counter (it was seen at most the smallest count times). */
        public int estimate(String item) {
            for (int slot = 0; slot < items.length; slot++) {
                if (items[slot].equals(item)) return counts[slot];
            }
            return -1;
        }
    }

    private static long codeOf(String word) {
        long h = 0;
        for (char letter : word.toCharArray()) h = (h * 31 + letter) & 0x7FFFFFFFL;
        return h;
    }

    /** A Count-Min sketch of two rows of `width` counters, as much memory as the k items and counts. */
    public static int countMin(List<String> stream, int width, String item) {
        int best = stream.size();
        for (int row = 0; row < 2; row++) {
            long column = ((A[row] * codeOf(item) + B[row]) % PRIME) % width;
            int counter = 0;
            for (String seen : stream) {
                if (((A[row] * codeOf(seen) + B[row]) % PRIME) % width == column) counter++;
            }
            best = Math.min(best, counter);
        }
        return best;
    }

    public static void run(Json input, Tracer t) {
        int k = input.get("counters").asInt();
        List<String> items = new ArrayList<>();
        for (Json item : input.get("stream").asList()) items.add(item.asString());
        t.legend("target", "Heavy");
        TracedSymbolQueue stream = t.symbolQueue("stream");
        for (String item : items) stream.push(item);
        MisraGries misraGries = new MisraGries(k, t);
        SpaceSaving spaceSaving = new SpaceSaving(k, t);
        int n = items.size();
        t.set("threshold", "more than " + n + "/" + (k + 1));
        while (!stream.isEmpty()) {
            String item = stream.pop();
            misraGries.add(item);
            spaceSaving.add(item);
        }

        // Compare with the exact counts, which take a counter for every different item.
        List<String> distinct = new ArrayList<>();
        for (String item : items) {
            if (!distinct.contains(item)) distinct.add(item);
        }
        TracedGrid compare = t.table("counts", distinct, List.of("exact", "Misra-Gries", "Space-Saving", "Count-Min"));
        List<String> heavy = new ArrayList<>();
        for (int row = 0; row < distinct.size(); row++) {
            String item = distinct.get(row);
            int exact = 0;
            for (String seen : items) {
                if (seen.equals(item)) exact++;
            }
            compare.set(row, 0, exact);
            compare.set(row, 1, misraGries.estimate(item));
            int saved = spaceSaving.estimate(item);
            if (saved >= 0) {
                compare.set(row, 2, saved);
            } else {
                compare.setText(row, 2, "-");
            }
            compare.set(row, 3, countMin(items, k, item));
            if (exact * (k + 1) > n) {
                compare.mark(row, 0, "target");
                heavy.add(item + " (" + exact + ")");
            }
        }
        if (!heavy.isEmpty()) {
            t.note("Seen more than " + n + "/" + (k + 1) + " times, so certain to hold a Misra-Gries counter: "
                    + String.join(", ", heavy));
        } else {
            t.note("No item is seen more than " + n + "/" + (k + 1) + " times: the counters promise nothing");
        }
        t.note("Misra-Gries counts are at most " + misraGries.rounds
                + " too low; Space-Saving counts at most 'over' too high");
    }
}
