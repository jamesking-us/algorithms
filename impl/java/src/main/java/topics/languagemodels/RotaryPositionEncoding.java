// Rotary position encoding: a query at position m and a key at position n are each turned by an
// angle proportional to their position before their dot product is taken. The product then depends
// only on the distance n - m: move both by the same amount and the score does not change. Adding a
// position vector instead, the older way, gives a score that changes when both are moved.
//
// Only the position arithmetic is shown: the query and key vectors are given, no model computes them.
package topics.languagemodels;

import algoviz.Fmath;
import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.TracedPlane;
import algoviz.TracedPlot;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class RotaryPositionEncoding {
    private static final int QUERY_AT = 0, KEY_AT = 1, DISTANCE = 2; // the first columns of the scores table; the score is in the last

    private RotaryPositionEncoding() {}

    /** One two-dimensional slice of the query and the key, and the angle one position turns it by. */
    public record Pair(double[] query, double[] key, double theta) {}

    /** The value to three decimal places, so that scores that differ only in the last bits read the same. */
    public static double rounded(double value) {
        return Math.floor(value * 1000.0 + 0.5) / 1000.0;
    }

    /** The vector turned anticlockwise by the angle. */
    public static double[] rotate(double[] v, double angle) {
        double c = Fmath.cos(angle);
        double s = Fmath.sin(angle);
        return new double[] {v[0] * c - v[1] * s, v[0] * s + v[1] * c};
    }

    /** Rotary encoding: turn the vector by position * theta. */
    public static double[] rotary(double[] v, int position, double theta) {
        return rotate(v, position * theta);
    }

    /** Absolute encoding: add the position's own vector, (cos, sin) of position * theta. */
    public static double[] additive(double[] v, int position, double theta) {
        double x = v[0] + Fmath.cos(position * theta);
        double y = v[1] + Fmath.sin(position * theta);
        return new double[] {x, y};
    }

    public static double[] encode(double[] v, int position, double theta, String mode) {
        return mode.equals("rotary") ? rotary(v, position, theta) : additive(v, position, theta);
    }

    /**
     * The attention score of a query at position m with a key at position n: the dot products of
     * the encoded pairs, added up.
     */
    public static double score(List<Pair> pairs, int m, int n, String mode) {
        double total = 0.0;
        for (Pair pair : pairs) {
            double[] q = encode(pair.query(), m, pair.theta(), mode);
            double[] k = encode(pair.key(), n, pair.theta(), mode);
            total += q[0] * k[0] + q[1] * k[1];
        }
        return total;
    }

    /** Score every case, showing each pair's query and key where the encoding puts them. */
    public static List<Double> compare(List<Pair> pairs, List<int[]> cases, String mode,
            List<TracedPlane> planes, TracedGrid table, TracedPlot chart) {
        List<int[]> dots = new ArrayList<>();
        for (int p = 0; p < pairs.size(); p++) {
            int q = planes.get(p).add(pairs.get(p).query()[0], pairs.get(p).query()[1], "q", "diamond");
            int k = planes.get(p).add(pairs.get(p).key()[0], pairs.get(p).key()[1], "k", "dot");
            dots.add(new int[] {q, k});
        }
        int last = table.cols() - 1; // the column of the score
        List<Double> scores = new ArrayList<>();
        for (int i = 0; i < cases.size(); i++) {
            int m = cases.get(i)[0];
            int n = cases.get(i)[1];
            int row = table.addRow(Integer.toString(i + 1));
            table.set(row, QUERY_AT, m);
            table.set(row, KEY_AT, n);
            table.set(row, DISTANCE, n - m);
            for (int p = 0; p < pairs.size(); p++) {
                Pair pair = pairs.get(p);
                TracedPlane plane = planes.get(p);
                double[] q = encode(pair.query(), m, pair.theta(), mode);
                double[] k = encode(pair.key(), n, pair.theta(), mode);
                plane.move(dots.get(p)[0], q[0], q[1]);
                plane.path("query", List.of(new double[] {0.0, 0.0}, new double[] {q[0], q[1]}), false, "pivot");
                plane.move(dots.get(p)[1], k[0], k[1]);
                plane.path("key", List.of(new double[] {0.0, 0.0}, new double[] {k[0], k[1]}), false, "tree");
                plane.pair(dots.get(p)[0], dots.get(p)[1]);
                if (pairs.size() > 1) {
                    table.setReal(row, DISTANCE + 1 + p, rounded(q[0] * k[0] + q[1] * k[1]));
                }
            }
            double value = rounded(score(pairs, m, n, mode));
            scores.add(value);
            table.setReal(row, last, value);
            // Does this case score the same as an earlier one with the same distance between the positions?
            for (int j = 0; j < i; j++) {
                if (cases.get(j)[1] - cases.get(j)[0] == n - m) {
                    table.mark(row, last, scores.get(j) == value ? "done" : "rejected");
                    break;
                }
            }
            chart.add("score", i + 1, value);
        }
        return scores;
    }

    private static double[] vector(Json item) {
        return new double[] {item.get(0).asDouble(), item.get(1).asDouble()};
    }

    public static void run(Json input, Tracer t) {
        t.legend("pivot", "Query");
        t.legend("tree", "Key");
        t.legend("done", "Same distance, same score");
        t.legend("rejected", "Same distance, different score");
        List<Pair> pairs = new ArrayList<>();
        for (Json pair : input.get("pairs").asList()) {
            pairs.add(new Pair(vector(pair.get("query")), vector(pair.get("key")), pair.get("theta").asDouble()));
        }
        String mode = input.get("mode").asString();
        List<int[]> cases = new ArrayList<>();
        for (Json item : input.get("cases").asList()) {
            cases.add(new int[] {item.get(0).asInt(), item.get(1).asInt()});
        }
        List<TracedPlane> planes = new ArrayList<>();
        List<String> columns = new ArrayList<>(List.of("query at", "key at", "distance"));
        for (int p = 0; p < pairs.size(); p++) {
            planes.add(t.plane(pairs.size() > 1 ? "pair " + (p + 1) : "vectors", input.get("plane")));
            if (pairs.size() > 1) {
                columns.add("pair " + (p + 1));
            }
        }
        columns.add("score");
        TracedGrid table = t.table("scores", List.of(), columns);
        TracedPlot chart = t.plot("score of each case", List.of("score"), "case", "score");
        t.set("encoding", mode);
        compare(pairs, cases, mode, planes, table, chart);
    }
}
