// Streaming quantiles with a KLL-style sketch: compactors of k items stacked in levels. Level h
// holds items that each stand for 2^h items of the stream. When a level is full it is sorted, every
// other item is kept, from a random first position, and the kept items move up a level with double
// the weight. The median or the 99th percentile is then read off the weighted items in order.
//
// Every compaction at level h moves any rank by at most 2^h, so the sum of those weights is a
// bound on the rank error that holds for every stream; the random offsets make most errors cancel.
package topics.hashing;

import algoviz.Json;
import algoviz.PlotOptions;
import algoviz.Prng;
import algoviz.TracedPlane;
import algoviz.TracedPlot;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Comparator;
import java.util.List;

public final class StreamingQuantiles {
    private StreamingQuantiles() {}

    /** A stored item: its value and its point on the plane. */
    record Item(int value, int point) {}

    /** A stored item with its weight, for answering queries. */
    record Weighted(int value, int level, int point) {
        int weight() {
            return 1 << level;
        }
    }

    /** Levels of at most k items; an item at level h weighs 2^h. k is even. */
    public static final class Sketch {
        private final int k;
        private final TracedPlane plane;
        private final Prng prng;
        private final boolean randomOffsets;
        private final Tracer t;
        final List<List<Item>> levels = new ArrayList<>(); // each item: (value, point on the plane)
        int bound = 0; // the most any rank can be off by: the weight of every compaction so far

        public Sketch(int k, TracedPlane plane, Prng prng, boolean randomOffsets, Tracer t) {
            this.k = k;
            this.plane = plane;
            this.prng = prng;
            this.randomOffsets = randomOffsets;
            this.t = t;
            levels.add(new ArrayList<>());
        }

        public int size() {
            int count = 0;
            for (List<Item> level : levels) count += level.size();
            return count;
        }

        public void insert(int value) {
            levels.get(0).add(new Item(value, plane.add(value, 0.0)));
            int h = 0;
            while (levels.get(h).size() >= k) {
                compact(h);
                h++;
            }
        }

        /** Sort a full level, keep every other item from a random start and move those up a level. */
        public void compact(int h) {
            List<Item> items = new ArrayList<>(levels.get(h));
            items.sort(Comparator.comparingInt(Item::value).thenComparingInt(Item::point)); // the same order in every language
            int offset = randomOffsets ? prng.nextInt(2) : 0;
            List<Item> kept = new ArrayList<>();
            List<Integer> dropped = new ArrayList<>();
            for (int i = offset; i < items.size(); i += 2) kept.add(items.get(i));
            for (int i = 1 - offset; i < items.size(); i += 2) dropped.add(items.get(i).point());
            t.set("compaction", "level " + h + ": keep positions " + offset + ", " + (offset + 2) + ", "
                    + (offset + 4) + ", ...");
            plane.markAll(dropped, "rejected");
            plane.removeAll(dropped);
            if (h + 1 == levels.size()) levels.add(new ArrayList<>());
            for (Item item : kept) plane.move(item.point(), item.value(), h + 1.0);
            levels.set(h, new ArrayList<>());
            levels.get(h + 1).addAll(kept);
            bound += 1 << h;
            t.set("rank error bound", bound);
        }

        /** Every stored item with its weight, in order of value; ties by level, then point. */
        public List<Weighted> weighted() {
            List<Weighted> items = new ArrayList<>();
            for (int h = 0; h < levels.size(); h++) {
                for (Item item : levels.get(h)) items.add(new Weighted(item.value(), h, item.point()));
            }
            items.sort(Comparator.comparingInt(Weighted::value).thenComparingInt(Weighted::level)
                    .thenComparingInt(Weighted::point));
            return items;
        }

        /** The estimated number of stream items at or below the value. */
        public int rank(int value) {
            int total = 0;
            for (Weighted item : weighted()) {
                if (item.value() <= value) total += item.weight();
            }
            return total;
        }

        /** The first stored item whose weighted rank reaches percent% of n. */
        public Weighted quantile(int percent, int n) {
            int total = 0;
            for (Weighted item : weighted()) {
                total += item.weight();
                if (total * 100 >= percent * n) return item;
            }
            throw new IllegalStateException("the weights add up to less than n");
        }
    }

    /** The highest level n items can reach: level h appears once k items of weight 2^(h-1) have been seen. */
    public static int topLevel(int k, int n) {
        int h = 0;
        while (k * (1 << h) <= n) h++;
        return h;
    }

    public static void run(Json input, Tracer t) {
        int k = input.get("k").asInt();
        int[] stream = input.get("stream").asIntArray();
        int n = stream.length;
        t.legend("rejected", "Discarded");
        t.legend("path", "Sketch answer");
        t.legend("target", "Exact answer");
        int levels = topLevel(k, n);
        double top = levels + 0.5;
        TracedPlane plane = t.plane("sketch", Json.parse("{\"x_min\": 0, \"x_max\": 1000, \"y_min\": -0.5, \"y_max\": "
                + top + ", \"x_label\": \"value\", \"y_label\": \"level\"}"));
        TracedPlot memory = t.plot("memory", List.of("stream", "sketch"), "items seen", "items stored",
                new PlotOptions().steps("sketch"));
        Sketch sketch = new Sketch(k, plane, new Prng(input.get("seed").asLong()), input.get("random_offsets").asBoolean(), t);
        List<Integer> seen = new ArrayList<>(); // the whole stream, which the sketch exists to avoid keeping: for comparison only
        for (int value : stream) {
            sketch.insert(value);
            seen.add(value);
            memory.add("stream", seen.size(), seen.size());
            memory.add("sketch", seen.size(), sketch.size());
        }

        List<Integer> ordered = new ArrayList<>(seen);
        ordered.sort(null);
        for (int percent : input.get("queries").asIntArray()) {
            Weighted answer = sketch.quantile(percent, n);
            int value = answer.value();
            int exact = ordered.get((percent * n + 99) / 100 - 1);
            plane.path("sketch answer", List.of(new double[] {value, -0.5}, new double[] {value, top}), false, "path");
            plane.path("exact answer", List.of(new double[] {exact, -0.5}, new double[] {exact, top}), false, "target");
            plane.probe(answer.point());
            int estimated = sketch.rank(value);
            int trueRank = 0;
            for (int v : seen) {
                if (v <= value) trueRank++;
            }
            t.note("p" + percent + ": the sketch says " + value + ", exactly it is " + exact + ". Rank of " + value
                    + ": " + estimated + " in the sketch, " + trueRank + " in the stream, off by "
                    + Math.abs(estimated - trueRank) + " (bound " + sketch.bound + ")");
        }
        t.note(n + " items seen, " + sketch.size() + " stored");
    }
}
