// Worley noise (cellular noise): the distance from each point to the nearest of a few random feature points.
//
// Scatter feature points at random. The noise at a point p is built from F1(p), the distance to the nearest feature
// point, and F2(p), the distance to the second nearest. F1 is 0 at every feature point and rises away from it, like
// cells seen under a microscope; F2 - F1 is 0 exactly where two features are equally near, so it draws the borders
// between the cells (the Voronoi diagram) and is large in their middles. Distances are Euclidean, computed with the
// exact-everywhere Fmath, or Manhattan (|dx| + |dy|), which makes the cells diamond-cornered.
package topics.simulation;

import algoviz.Fmath;
import algoviz.Json;
import algoviz.Prng;
import algoviz.TracedGrid;
import algoviz.TracedPlane;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class WorleyNoise {
    private WorleyNoise() {}

    /** The nearest and second-nearest features and their distances F1 and F2. */
    record Nearest(int first, int second, double f1, double f2) {}

    /** How far apart two points are that differ by (dx, dy). */
    static double distance(String metric, double dx, double dy) {
        if (metric.equals("manhattan")) {
            return Math.abs(dx) + Math.abs(dy);
        }
        double squared = dx * dx + dy * dy;
        if (squared == 0.0) {
            return 0.0;
        }
        return Fmath.exp(0.5 * Fmath.log(squared)); // the square root, the same in every language
    }

    /**
     * The nearest and second-nearest features to (x, y) and their distances F1 and F2. Ties go to the feature listed
     * first. With a single feature there is no second: it is -1 and F2 is F1.
     */
    static Nearest twoNearest(List<double[]> features, String metric, double x, double y) {
        int first = -1;
        int second = -1;
        double f1 = 0.0;
        double f2 = 0.0;
        for (int k = 0; k < features.size(); k++) {
            double d = distance(metric, x - features.get(k)[0], y - features.get(k)[1]);
            if (first < 0 || d < f1) {
                second = first;
                f2 = f1;
                first = k;
                f1 = d;
            } else if (second < 0 || d < f2) {
                second = k;
                f2 = d;
            }
        }
        if (second < 0) {
            f2 = f1;
        }
        return new Nearest(first, second, f1, f2);
    }

    /** F1 or F2 - F1 at (x, y). */
    static double noise(List<double[]> features, String metric, String pattern, double x, double y) {
        Nearest near = twoNearest(features, metric, x, y);
        return pattern.equals("F1") ? near.f1() : near.f2() - near.f1();
    }

    /**
     * Fill the table with the noise at the centre of every unit square, moving a probe over the plane and joining it
     * to the features it measures from, then colour the whole plane with the noise.
     */
    static void worley(TracedPlane plane, TracedGrid table, List<double[]> features, String metric, String pattern,
                       int size) {
        int probe = plane.add(0.5, 0.5, "sample", "diamond");
        for (int r = 0; r < size; r++) {
            double y = size - r - 0.5; // the table's top row is the top of the plane
            for (int c = 0; c < size; c++) {
                double x = c + 0.5;
                plane.move(probe, x, y);
                Nearest near = twoNearest(features, metric, x, y);
                plane.pair(probe, near.first());
                if (pattern.equals("F1")) {
                    table.setReal(r, c, near.f1());
                } else {
                    if (near.second() >= 0) {
                        plane.pair(probe, near.second());
                    }
                    table.setReal(r, c, near.f2() - near.f1());
                }
            }
        }
        plane.remove(probe);
        plane.setField(4 * size + 1, 4 * size + 1, (x, y) -> noise(features, metric, pattern, x, y), false);
    }

    public static void run(Json input, Tracer t) {
        int size = input.get("size").asInt();
        Prng prng = new Prng(input.get("seed").asLong());
        TracedPlane plane = t.plane("noise", Json.parse("{\"x_min\": 0, \"x_max\": " + size + ", \"y_min\": 0, \"y_max\": "
                + size + "}"));
        List<double[]> features = new ArrayList<>();
        int count = input.get("features").asInt();
        for (int k = 0; k < count; k++) {
            double x = size * prng.nextDouble();
            double y = size * prng.nextDouble();
            features.add(new double[] {x, y});
            plane.add(x, y, "f" + k, "dot");
        }
        List<String> rowLabels = new ArrayList<>();
        List<String> colLabels = new ArrayList<>();
        for (int k = 0; k < size; k++) {
            rowLabels.add((size - 1 - k) + ".5");
            colLabels.add(k + ".5");
        }
        TracedGrid table = t.table("samples", rowLabels, colLabels);
        String pattern = input.get("pattern").asString();
        String metric = input.get("metric").asString();
        t.set("pattern", pattern);
        t.set("metric", metric);
        worley(plane, table, features, metric, pattern, size);
    }
}
