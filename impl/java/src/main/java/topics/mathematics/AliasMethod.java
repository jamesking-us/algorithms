// The alias method (Vose's version): rearrange n probabilities into n columns of equal height, each holding
// at most two outcomes, so that a sample takes one uniform column and one biased coin, whatever n is.
//
// Shares are kept exactly as integers: a weight w out of a total W becomes w * n, and a full column is W.
package topics.mathematics;

import algoviz.Json;
import algoviz.Prng;
import algoviz.TracedArray;
import algoviz.TracedGrid;
import algoviz.TracedPlane;
import algoviz.TracedSymbolStack;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;

public final class AliasMethod {
    private AliasMethod() {}

    /** The number to two decimal places without trailing zeros, written the same way in every language. */
    static String decimal(double value) {
        long hundredths = (long) Math.floor(Math.abs(value) * 100.0 + 0.5);
        String text = Long.toString(hundredths / 100);
        if (hundredths % 100 != 0) {
            text += "." + (hundredths % 100 / 10);
            if (hundredths % 10 != 0) {
                text += hundredths % 10;
            }
        }
        return value < 0.0 && hundredths > 0 ? "-" + text : text;
    }

    /** The rectangle of column i from height lo to height hi. */
    static List<double[]> bar(int i, double lo, double hi) {
        return List.of(new double[] {i + 0.1, lo}, new double[] {i + 0.9, lo}, new double[] {i + 0.9, hi},
                new double[] {i + 0.1, hi});
    }

    static int sum(int[] values) {
        int total = 0;
        for (int v : values) {
            total += v;
        }
        return total;
    }

    /**
     * Each column's own share (out of the total weight), its alias (or -1), and the plane points that stand for its
     * own part and its alias part.
     */
    record Table(int[] own, int[] alias, int[] ownPoint, int[] aliasPoint) {}

    /** Vose's construction. */
    static Table build(TracedPlane plane, List<String> labels, int[] weights, Tracer t) {
        int n = weights.length;
        int total = sum(weights);
        int[] scaled = new int[n]; // the share of each outcome, times n: a full column is `total`
        for (int i = 0; i < n; i++) {
            scaled[i] = weights[i] * n;
        }
        Table table = new Table(new int[n], new int[n], new int[n], new int[n]);
        Arrays.fill(table.alias(), -1);
        Arrays.fill(table.ownPoint(), -1);
        Arrays.fill(table.aliasPoint(), -1);
        TracedSymbolStack small = t.symbolStack("small");
        TracedSymbolStack large = t.symbolStack("large");
        for (int i = 0; i < n; i++) {
            plane.path(labels.get(i), bar(i, 0.0, (double) scaled[i] / total), true,
                    scaled[i] < total ? "frontier" : "visited", true);
        }
        for (int i = 0; i < n; i++) {
            if (scaled[i] < total) {
                small.push(labels.get(i));
            } else {
                large.push(labels.get(i));
            }
        }
        t.note("Each outcome's probability times n is drawn as a bar: a full column is 1. Bars below 1 go on the small "
                + "list, the rest on the large list");
        while (!small.isEmpty() && !large.isEmpty()) {
            int lo = labels.indexOf(small.pop());
            int hi = labels.indexOf(large.pop());
            table.own()[lo] = scaled[lo];
            table.alias()[lo] = hi;
            double top = (double) scaled[lo] / total;
            plane.path(labels.get(lo), bar(lo, 0.0, top), true, "done", true);
            plane.path(labels.get(hi) + " in column " + labels.get(lo), bar(lo, top, 1.0), true, "path", true);
            table.ownPoint()[lo] = plane.add(lo + 0.5, top / 2, labels.get(lo), "dot");
            table.aliasPoint()[lo] = plane.add(lo + 0.5, (top + 1.0) / 2, labels.get(hi), "diamond");
            scaled[hi] = scaled[hi] + scaled[lo] - total; // what the large one gave away to fill the column
            plane.path(labels.get(hi), bar(hi, 0.0, (double) scaled[hi] / total), true,
                    scaled[hi] < total ? "frontier" : "visited", true);
            if (scaled[hi] < total) {
                small.push(labels.get(hi));
            } else {
                large.push(labels.get(hi));
            }
        }
        // Whatever is left is exactly full: the shares always add up to n columns.
        for (TracedSymbolStack stack : List.of(large, small)) {
            while (!stack.isEmpty()) {
                int i = labels.indexOf(stack.pop());
                table.own()[i] = total;
                plane.path(labels.get(i), bar(i, 0.0, 1.0), true, "done", true);
                table.ownPoint()[i] = plane.add(i + 0.5, 0.5, labels.get(i), "dot");
            }
        }
        return table;
    }

    /**
     * One draw: a column uniformly at random, then a coin that keeps the column's own outcome with probability
     * own / total. Returns the outcome and the column.
     */
    static int[] sample(Table table, int total, Prng prng) {
        int column = prng.nextInt(table.own().length);
        int coin = prng.nextInt(total);
        return new int[] {coin < table.own()[column] ? column : table.alias()[column], column};
    }

    /**
     * The plain way to draw: a point along the weights laid end to end, found by walking the running sum.
     * Returns the number of comparisons.
     */
    static int linearSearch(int[] weights, Prng prng) {
        int point = prng.nextInt(sum(weights));
        int running = 0;
        for (int i = 0; i < weights.length; i++) {
            running += weights[i];
            if (point < running) {
                return i + 1;
            }
        }
        return weights.length;
    }

    /** Build the table, draw `samples` outcomes from it and return how often each came up. */
    static int[] aliasMethod(List<String> labels, int[] weights, int samples, int shown, Prng prng, Tracer t) {
        int n = weights.length;
        int total = sum(weights);
        int heaviest = 0;
        for (int w : weights) {
            heaviest = Math.max(heaviest, w);
        }
        double tallest = (double) (heaviest * n) / total;
        TracedPlane plane = t.plane("columns", Json.parse("{\"x_min\": 0, \"x_max\": " + n + ", \"y_min\": 0, \"y_max\": "
                + 1.15 * Math.max(1.0, tallest) + ", \"x_label\": \"column\", \"y_label\": \"probability times n\"}"));
        plane.path("full", List.of(new double[] {0.0, 1.0}, new double[] {n, 1.0}), false, null);
        Table table = build(plane, labels, weights, t);
        t.note("Every column is full and holds at most two outcomes. To sample: pick a column (1 in " + n + "), then keep its "
                + "own outcome with probability equal to its own height, else take its alias");
        int[] counts = new int[n];
        TracedArray histogram = t.labelledArray("samples", counts, labels);
        for (int k = 0; k < samples; k++) {
            if (k == shown) {
                t.note("Skipping ahead: " + (samples - shown) + " more samples, each one column and one coin");
                t.pause();
            }
            int[] drawn = sample(table, total, prng);
            int outcome = drawn[0];
            int column = drawn[1];
            counts[outcome]++;
            if (k < shown) {
                plane.probe(outcome == column ? table.ownPoint()[column] : table.aliasPoint()[column]);
                histogram.set(outcome, counts[outcome]);
            }
        }
        t.resume();
        for (int i = 0; i < n; i++) {
            histogram.set(i, counts[i]);
        }
        TracedGrid check = t.table("check", List.of("target", "drawn"), labels);
        for (int i = 0; i < n; i++) {
            check.set(0, i, samples * weights[i] / total);
            check.set(1, i, counts[i]);
        }
        int comparisons = 0;
        for (int k = 0; k < samples; k++) {
            comparisons += linearSearch(weights, prng);
        }
        t.set("linear search comparisons", comparisons);
        t.note("The target row is samples x probability, rounded down. Drawing the same number by walking the running "
                + "sum took " + decimal((double) comparisons / samples) + " comparisons per sample on average; the alias "
                + "table takes one column and one coin, however many outcomes there are");
        return counts;
    }

    public static void run(Json input, Tracer t) {
        t.legend("frontier", "Below 1: small");
        t.legend("visited", "1 or more: large");
        t.legend("done", "Own share");
        t.legend("path", "Alias share");
        List<String> labels = new ArrayList<>();
        for (Json label : input.get("labels").asList()) {
            labels.add(label.asString());
        }
        aliasMethod(labels, input.get("weights").asIntArray(), input.get("samples").asInt(), input.get("shown").asInt(),
                new Prng(input.get("seed").asLong()), t);
    }
}
