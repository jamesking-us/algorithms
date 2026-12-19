// Product quantization: compress vectors for nearest-neighbour search. Each vector is cut into a few parts;
// k-means over each part separately gives a small codebook of centroids, and a vector is stored as the number of
// the nearest centroid in each part, a few small numbers in place of all its coordinates. To search, the squared
// distance from the query's part to every centroid of that part goes in a lookup table once; the distance to any
// stored vector is then the sum of one table entry per part (asymmetric distance: the query is not compressed).
// The ranking this gives is compared with exact search.
//
// The plane shows the first part only (its first two coordinates): its points coloured by code, its centroids and
// the query. The other parts are trained the same way without being drawn.
package topics.languagemodels;

import algoviz.Json;
import algoviz.Prng;
import algoviz.TracedGrid;
import algoviz.TracedPlane;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;

public final class ProductQuantization {
    private static final double LOW = 0.0, HIGH = 10.0; // the range the data is drawn from

    private ProductQuantization() {}

    /** The squared Euclidean distance between two vectors of the same length. */
    static double squared(double[] a, double[] b) {
        double total = 0.0;
        for (int k = 0; k < a.length; k++) {
            double d = a[k] - b[k];
            total += d * d;
        }
        return total;
    }

    /** Part m of a vector: its coordinates m*width to (m+1)*width - 1. */
    static double[] partOf(double[] v, int m, int width) {
        return Arrays.copyOfRange(v, m * width, (m + 1) * width);
    }

    /** The centroid closest to the point; the first of them if several are equally close. */
    static int nearest(double[] point, List<double[]> centroids) {
        int best = 0;
        double bestDistance = squared(point, centroids.get(0));
        for (int c = 1; c < centroids.size(); c++) {
            double distance = squared(point, centroids.get(c));
            if (distance < bestDistance) {
                best = c;
                bestDistance = distance;
            }
        }
        return best;
    }

    /** Vector numbers from the nearest to the farthest; equal distances keep their order. */
    static List<Integer> ranked(double[] distances) {
        List<Integer> order = new ArrayList<>();
        for (int i = 0; i < distances.length; i++) {
            int k = order.size();
            while (k > 0 && distances[order.get(k - 1)] > distances[i]) {
                k--;
            }
            order.add(k, i);
        }
        return order;
    }

    /** One vector: around a randomly chosen centre, or anywhere in the range. */
    static double[] draw(Prng prng, int dims, boolean clustered, List<double[]> centres, double spread) {
        double[] v = new double[dims];
        if (clustered) {
            double[] centre = centres.get(prng.nextInt(centres.size()));
            for (int k = 0; k < dims; k++) {
                v[k] = centre[k] + spread * prng.nextGaussian();
            }
        } else {
            for (int k = 0; k < dims; k++) {
                v[k] = LOW + (HIGH - LOW) * prng.nextDouble();
            }
        }
        return v;
    }

    /** The codebook of one part and the code of every vector in it. */
    record Codebook(List<double[]> centroids, int[] codes) {}

    /**
     * Lloyd's k-means, started from k distinct points chosen at random. With a plane (which may be null), the
     * points' groups and the centroids are shown as they change.
     */
    static Codebook kmeans(List<double[]> points, int k, int iterations, Prng prng, TracedPlane plane, Tracer t) {
        List<Integer> starts = new ArrayList<>();
        while (starts.size() < k) {
            int i = prng.nextInt(points.size());
            if (!starts.contains(i)) {
                starts.add(i);
            }
        }
        List<double[]> centroids = new ArrayList<>();
        for (int i : starts) {
            centroids.add(points.get(i).clone());
        }
        List<Integer> shown = new ArrayList<>();
        if (plane != null) {
            for (int c = 0; c < k; c++) {
                shown.add(plane.add(centroids.get(c)[0], centroids.get(c)[1], "c" + c, "diamond"));
            }
        }
        int[] codes = new int[points.size()];
        Arrays.fill(codes, -1);
        for (int iteration = 1; iteration <= iterations; iteration++) {
            int changed = 0;
            for (int i = 0; i < points.size(); i++) {
                int code = nearest(points.get(i), centroids);
                if (code != codes[i]) {
                    codes[i] = code;
                    changed++;
                    if (plane != null) {
                        plane.group(i, code);
                    }
                }
            }
            if (plane != null) {
                t.set("iteration", iteration);
                t.set("codes changed", changed);
            }
            if (changed == 0) {
                break;
            }
            for (int c = 0; c < k; c++) {
                int members = 0;
                double[] mean = new double[centroids.get(c).length];
                for (int i = 0; i < points.size(); i++) {
                    if (codes[i] == c) {
                        members++;
                        for (int d = 0; d < mean.length; d++) {
                            mean[d] += points.get(i)[d];
                        }
                    }
                }
                if (members > 0) { // an empty cluster keeps its centroid
                    for (int d = 0; d < mean.length; d++) {
                        mean[d] = mean[d] / members;
                    }
                    centroids.set(c, mean);
                    if (plane != null) {
                        plane.move(shown.get(c), mean[0], mean[1]);
                    }
                }
            }
        }
        return new Codebook(centroids, codes);
    }

    /** For one more query, untraced: how many of the true top nearest vectors the codes also rank in the top. */
    static int overlap(double[] query, List<double[]> vectors, List<Codebook> codebooks, int top) {
        int parts = codebooks.size();
        int width = query.length / parts;
        double[] approximate = new double[vectors.size()];
        double[] exact = new double[vectors.size()];
        for (int i = 0; i < vectors.size(); i++) {
            for (int m = 0; m < parts; m++) {
                Codebook book = codebooks.get(m);
                approximate[i] += squared(partOf(query, m, width), book.centroids().get(book.codes()[i]));
            }
            exact[i] = squared(vectors.get(i), query);
        }
        List<Integer> truth = ranked(exact).subList(0, top);
        int found = 0;
        for (int i : ranked(approximate).subList(0, top)) {
            if (truth.contains(i)) {
                found++;
            }
        }
        return found;
    }

    /** The number to two decimal places without trailing zeros, written the same way in every language. */
    public static String decimal(double value) {
        long hundredths = (long) (Math.abs(value) * 100.0 + 0.5);
        String text = Long.toString(hundredths / 100);
        if (hundredths % 100 != 0) {
            text += "." + (hundredths % 100 / 10);
            if (hundredths % 10 != 0) {
                text += hundredths % 10;
            }
        }
        return value < 0.0 && hundredths > 0 ? "-" + text : text;
    }

    public static void run(Json input, Tracer t) {
        t.legend("target", "Among the true nearest");
        t.legend("rejected", "Not among the true nearest");
        Prng prng = new Prng(input.get("seed").asLong());
        int count = input.get("count").asInt();
        int dims = input.get("dims").asInt();
        int parts = input.get("parts").asInt();
        int k = input.get("centroids").asInt();
        int width = dims / parts;
        boolean clustered = input.get("data").asString().equals("clustered");
        double spread = input.get("spread").asDouble();
        List<double[]> centres = new ArrayList<>();
        for (int c = 0; c < input.get("clusters").asInt(); c++) {
            double[] centre = new double[dims];
            for (int d = 0; d < dims; d++) {
                centre[d] = LOW + 1.0 + (HIGH - LOW - 2.0) * prng.nextDouble();
            }
            centres.add(centre);
        }
        List<double[]> vectors = new ArrayList<>();
        for (int i = 0; i < count; i++) {
            vectors.add(draw(prng, dims, clustered, centres, spread));
        }
        double[] query = draw(prng, dims, clustered, centres, spread);
        List<String> names = new ArrayList<>();
        for (int i = 0; i < count; i++) {
            names.add("v" + (i + 1));
        }
        TracedPlane plane = t.plane("part 1", input.get("plane"));
        for (int i = 0; i < count; i++) {
            plane.add(vectors.get(i)[0], vectors.get(i)[1], names.get(i), "dot");
        }
        int q = plane.add(query[0], query[1], "q", "diamond");
        plane.mark(q, "target");
        // Train one codebook per part; only the first is drawn.
        List<Codebook> codebooks = new ArrayList<>();
        for (int m = 0; m < parts; m++) {
            List<double[]> sub = new ArrayList<>();
            for (double[] v : vectors) {
                sub.add(partOf(v, m, width));
            }
            if (m == 1) {
                t.note("Part 1 has its " + k + " centroids. The other parts are trained the same way, without being drawn");
            }
            codebooks.add(kmeans(sub, k, input.get("iterations").asInt(), prng, m == 0 ? plane : null, t));
        }
        List<String> partNames = new ArrayList<>();
        for (int m = 0; m < parts; m++) {
            partNames.add("part " + (m + 1));
        }
        List<String> columns = new ArrayList<>(partNames);
        columns.add("PQ");
        columns.add("exact");
        TracedGrid stored = t.table("codes", names, columns);
        for (int i = 0; i < count; i++) {
            for (int m = 0; m < parts; m++) {
                stored.set(i, m, codebooks.get(m).codes()[i]);
            }
        }
        t.note("Each vector of " + dims + " numbers is now stored as " + parts + " codes of 0 to " + (k - 1));
        List<String> centroidNames = new ArrayList<>();
        for (int c = 0; c < k; c++) {
            centroidNames.add("c" + c);
        }
        TracedGrid lookup = t.table("query to centroids", partNames, centroidNames);
        for (int m = 0; m < parts; m++) {
            double[] part = partOf(query, m, width);
            for (int c = 0; c < k; c++) {
                lookup.setReal(m, c, squared(part, codebooks.get(m).centroids().get(c)));
            }
        }
        double[] approximate = new double[count];
        double[] exact = new double[count];
        for (int i = 0; i < count; i++) {
            for (int m = 0; m < parts; m++) {
                approximate[i] += lookup.getReal(m, codebooks.get(m).codes()[i]);
            }
            stored.setReal(i, parts, approximate[i]);
            exact[i] = squared(vectors.get(i), query);
            stored.setReal(i, parts + 1, exact[i]);
        }
        List<Integer> byPq = ranked(approximate);
        List<Integer> byExact = ranked(exact);
        int top = input.get("top").asInt();
        List<String> ranks = new ArrayList<>();
        for (int r = 0; r < top; r++) {
            ranks.add(Integer.toString(r + 1));
        }
        TracedGrid results = t.table("nearest", ranks, List.of("exact", "PQ"));
        List<Integer> trueTop = byExact.subList(0, top);
        int found = 0;
        for (int r = 0; r < top; r++) {
            results.setText(r, 0, names.get(byExact.get(r)));
            results.setText(r, 1, names.get(byPq.get(r)));
            if (trueTop.contains(byPq.get(r))) {
                found++;
                results.mark(r, 1, "target");
            } else {
                results.mark(r, 1, "rejected");
            }
        }
        plane.mark(byExact.get(0), "target");
        t.note("Of the " + top + " true nearest vectors, product quantization ranks " + found + " in its top " + top
                + ", reading " + parts + " table entries per vector instead of " + dims + " coordinates");
        int others = input.get("more_queries").asInt();
        int total = 0;
        for (int j = 0; j < others; j++) {
            total += overlap(draw(prng, dims, clustered, centres, spread), vectors, codebooks, top);
        }
        t.note("Over " + others + " more queries drawn the same way, it ranks " + decimal((double) total / others) + " of the true "
                + top + " in its top " + top + " on average");
    }
}
