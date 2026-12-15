// Embedding similarity search: rank texts by the cosine of the angle between each text's embedding
// vector and the query's, and keep the k best. The vectors are given; a real system gets them from a model.
package topics.languagemodels;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.TracedPlane;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class EmbeddingSearch {
    private EmbeddingSearch() {}

    private static final String NAMES = "ABCDEFGHIJKLMNOP";
    private static final int DOT = 0, LENGTH2 = 1, COSINE = 2, RANK = 3;

    /** Newton's method with a fixed number of steps, so that every language gets the same digits. */
    public static double squareRoot(double x) {
        if (x <= 0.0) {
            return 0.0;
        }
        double root = x > 1.0 ? x : 1.0;
        for (int step = 0; step < 40; step++) {
            root = 0.5 * (root + x / root);
        }
        return root;
    }

    /** The cosine of the angle between two vectors, from their dot product and squared lengths. */
    public static double cosine(double dot, double length2, double queryLength2) {
        if (length2 * queryLength2 <= 0.0) {
            return 0.0; // a vector of length zero points nowhere: call it unrelated
        }
        return dot / squareRoot(length2 * queryLength2);
    }

    /**
     * Is vector a at a smaller angle to the query than vector b?
     *
     * <p>The query's length is the same on both sides, so this compares dot·|dot| / length², which is
     * the cosine squared with its sign kept. Cross-multiplying leaves no division and no square root.
     */
    public static boolean moreSimilar(double dotA, double length2A, double dotB, double length2B) {
        return dotA * Math.abs(dotA) * length2B > dotB * Math.abs(dotB) * length2A;
    }

    /** The k vectors most similar to the query, most similar first. Of two equally similar, the earlier comes first. */
    public static List<Integer> topK(TracedPlane plane, TracedGrid table, int query, List<Integer> points, int k) {
        double qx = plane.x(query);
        double qy = plane.y(query);
        double queryLength2 = qx * qx + qy * qy;
        List<Double> dots = new ArrayList<>();
        List<Double> lengths = new ArrayList<>();
        List<Integer> best = new ArrayList<>();
        for (int i = 0; i < points.size(); i++) {
            plane.pair(query, points.get(i));
            double x = plane.x(points.get(i));
            double y = plane.y(points.get(i));
            double dot = qx * x + qy * y;
            double length2 = x * x + y * y;
            table.setReal(i, DOT, dot);
            table.setReal(i, LENGTH2, length2);
            table.setReal(i, COSINE, cosine(dot, length2, queryLength2));
            dots.add(dot);
            lengths.add(length2 > 0.0 ? length2 : 1.0);
            // Find where this vector belongs among the best found so far.
            int place = best.size();
            while (place > 0 && moreSimilar(dot, lengths.get(i), dots.get(best.get(place - 1)), lengths.get(best.get(place - 1)))) {
                place--;
            }
            if (place < k) {
                best.add(place, i);
                plane.mark(points.get(i), "frontier");
                if (best.size() > k) {
                    plane.mark(points.get(best.get(k)), "idle");
                    best.remove(k);
                }
            }
        }
        return best;
    }

    /** The straight line from the origin to a position. */
    private static List<double[]> arrow(double x, double y) {
        return List.of(new double[] {0.0, 0.0}, new double[] {x, y});
    }

    public static void run(Json input, Tracer t) {
        TracedPlane plane = t.plane("embeddings", input.get("plane"));
        List<Json> texts = input.get("texts").asList();
        List<String> rows = new ArrayList<>();
        for (int i = 0; i < texts.size(); i++) {
            rows.add(NAMES.charAt(i) + ": " + texts.get(i).get("text").asString());
        }
        TracedGrid table = t.table("similarity", rows, List.of("dot product", "length squared", "cosine", "rank"));
        t.legend("frontier", "Among the k best so far");
        t.legend("path", "In the top k");
        t.legend("target", "Query");
        List<Integer> points = new ArrayList<>();
        for (int i = 0; i < texts.size(); i++) {
            double x = texts.get(i).get("vector").get(0).asDouble();
            double y = texts.get(i).get("vector").get(1).asDouble();
            points.add(plane.add(x, y, String.valueOf(NAMES.charAt(i)), "dot"));
            plane.path("vector " + NAMES.charAt(i), arrow(x, y), false, null);
        }
        Json asked = input.get("query");
        double qx = asked.get("vector").get(0).asDouble();
        double qy = asked.get("vector").get(1).asDouble();
        int query = plane.add(qx, qy, "q", "diamond");
        plane.mark(query, "target");
        plane.path("query vector", arrow(qx, qy), false, "target");
        t.set("query", asked.get("text").asString());
        int k = input.get("k").asInt();
        t.set("k", k);

        List<Integer> best = topK(plane, table, query, points, k);
        List<String> names = new ArrayList<>();
        for (int rank = 0; rank < best.size(); rank++) {
            int i = best.get(rank);
            table.set(i, RANK, rank + 1);
            table.mark(i, RANK, "path");
            plane.mark(points.get(i), "path");
            plane.path("vector " + NAMES.charAt(i), arrow(plane.x(points.get(i)), plane.y(points.get(i))), false, "path");
            names.add(String.valueOf(NAMES.charAt(i)));
        }
        t.set("top k", String.join(", ", names));
    }
}
