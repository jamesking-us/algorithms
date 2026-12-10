// Isolation forest: cut the plane at random until every point stands alone; the points that are cut off soonest are the anomalies.
//
// Each tree picks a coordinate at random and a cut at random between the smallest and largest value of that
// coordinate, splits the points in two, and carries on in each half. A point far from the rest is likely to be
// separated by one of the first cuts; a point in a dense cluster needs many. The number of cuts it takes, the
// path length, averaged over several trees and compared with what a random point of a sample this size would
// need, gives the anomaly score 2^-(average / c(n)): near 1 for anomalies, near 1/2 or below for ordinary points.
package topics.machinelearning;

import algoviz.Fmath;
import algoviz.Json;
import algoviz.Prng;
import algoviz.TracedGrid;
import algoviz.TracedPlane;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class IsolationForest {
    private IsolationForest() {}

    private static final double EULER = 0.5772156649015329;
    private static final double LN2 = 0.6931471805599453;

    /** c(n): the average path length of an unsuccessful search in a binary search tree of n points. */
    public static double averagePath(int n) {
        if (n <= 1) {
            return 0.0;
        }
        double harmonic = Fmath.log(n - 1.0) + EULER;
        return 2.0 * harmonic - 2.0 * (n - 1.0) / n;
    }

    private static final class Forest {
        private final TracedPlane plane;
        private final TracedGrid lengths;
        private final List<Integer> points;
        private final Prng prng;
        private final int maxDepth;
        private int cuts; // cuts drawn in the current tree

        Forest(TracedPlane plane, TracedGrid lengths, List<Integer> points, Prng prng, int maxDepth) {
            this.plane = plane;
            this.lengths = lengths;
            this.points = points;
            this.prng = prng;
            this.maxDepth = maxDepth;
        }

        /** Isolate the points {@code members} (indices into the data) inside box = {x_lo, x_hi, y_lo, y_hi}. */
        void grow(int tree, List<Integer> members, double[] box, int depth) {
            if (members.size() == 1 || depth == maxDepth) {
                leaf(tree, members, depth);
                return;
            }
            double[] lo = new double[2];
            double[] hi = new double[2];
            for (int a = 0; a < 2; a++) {
                lo[a] = coordinate(members.get(0), a);
                hi[a] = lo[a];
                for (int i : members) {
                    double value = coordinate(i, a);
                    lo[a] = Math.min(lo[a], value);
                    hi[a] = Math.max(hi[a], value);
                }
            }
            if (lo[0] == hi[0] && lo[1] == hi[1]) {
                leaf(tree, members, depth); // identical points: no cut can separate them
                return;
            }
            int axis = prng.nextInt(2);
            if (lo[axis] == hi[axis]) {
                axis = 1 - axis; // every point has the same value here: cut the other way
            }
            double cut = lo[axis] + prng.nextDouble() * (hi[axis] - lo[axis]);
            draw(axis, cut, box);
            List<Integer> left = new ArrayList<>();
            List<Integer> right = new ArrayList<>();
            for (int i : members) {
                if (coordinate(i, axis) < cut) {
                    left.add(i);
                } else {
                    right.add(i);
                }
            }
            double[] leftBox = box.clone();
            double[] rightBox = box.clone();
            leftBox[2 * axis + 1] = cut;
            rightBox[2 * axis] = cut;
            if (!left.isEmpty()) {
                grow(tree, left, leftBox, depth + 1);
            }
            if (!right.isEmpty()) {
                grow(tree, right, rightBox, depth + 1);
            }
        }

        private double coordinate(int i, int axis) {
            return axis == 0 ? plane.x(points.get(i)) : plane.y(points.get(i));
        }

        /** Show the cut as a segment across the box it splits. */
        private void draw(int axis, double cut, double[] box) {
            cuts++;
            List<double[]> ends = axis == 0
                    ? List.of(new double[] {cut, box[2]}, new double[] {cut, box[3]})
                    : List.of(new double[] {box[0], cut}, new double[] {box[1], cut});
            plane.path("cut " + cuts, ends, false, null);
        }

        /** The points that reached this leaf: their path length is the depth, plus c(size) if several remain. */
        private void leaf(int tree, List<Integer> members, int depth) {
            double length = depth + averagePath(members.size());
            for (int i : members) {
                plane.probe(points.get(i));
                lengths.setReal(i, tree, length);
            }
        }

        /** Remove the cuts of the tree just finished. */
        void clear() {
            for (int k = 1; k <= cuts; k++) {
                plane.path("cut " + k, List.of(), false, null);
            }
            cuts = 0;
        }
    }

    /** Grow the trees, then score every point from its average path length. Returns the scores. */
    public static List<Double> isolate(TracedPlane plane, TracedGrid lengths, Tracer t, List<Integer> points, int trees,
            long seed, int maxDepth, double threshold) {
        Forest forest = new Forest(plane, lengths, points, new Prng(seed), maxDepth);
        int n = points.size();
        double[] whole = {plane.xMin(), plane.xMax(), plane.yMin(), plane.yMax()};
        for (int tree = 0; tree < trees; tree++) {
            t.set("tree", tree + 1);
            if (tree > 0) {
                forest.clear();
            }
            List<Integer> everyone = new ArrayList<>();
            for (int i = 0; i < n; i++) {
                everyone.add(i);
            }
            forest.grow(tree, everyone, whole, 0);
        }
        double norm = averagePath(n);
        t.set("c(n)", norm);
        List<Double> scores = new ArrayList<>();
        for (int i = 0; i < n; i++) {
            double total = 0.0;
            for (int tree = 0; tree < trees; tree++) {
                total += lengths.realValue(i, tree);
            }
            double mean = total / trees;
            lengths.setReal(i, trees, mean);
            double score = norm > 0.0 ? Fmath.exp(-mean / norm * LN2) : 0.5;
            lengths.setReal(i, trees + 1, score);
            scores.add(score);
            if (score > threshold) {
                plane.mark(points.get(i), "target");
                lengths.mark(i, trees + 1, "target");
            }
        }
        return scores;
    }

    public static void run(Json input, Tracer t) {
        t.legend("target", "Anomaly");
        TracedPlane plane = t.plane("data", input.get("plane"));
        List<String> names = new ArrayList<>();
        List<Integer> points = new ArrayList<>();
        for (Json item : input.get("points").asList()) {
            names.add(String.valueOf((char) ('A' + names.size())));
            points.add(plane.add(item.get(0).asDouble(), item.get(1).asDouble(), names.get(names.size() - 1), "dot"));
        }
        int trees = input.get("trees").asInt();
        List<String> columns = new ArrayList<>();
        for (int k = 1; k <= trees; k++) {
            columns.add("tree " + k);
        }
        columns.add("mean");
        columns.add("score");
        TracedGrid lengths = t.table("path lengths", names, columns);
        isolate(plane, lengths, t, points, trees, input.get("seed").asLong(), input.get("max_depth").asInt(),
                input.get("threshold").asDouble());
    }
}
