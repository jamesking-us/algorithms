// Closest pair of points by divide and conquer: split with a line, solve each side, check a strip.
package topics.recursion;

import algoviz.Json;
import algoviz.TracedPlane;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Comparator;
import java.util.List;

/**
 * Finds the two points of a plane that are nearest to each other.
 *
 * <p>The points are numbered from left to right, so points lo..hi are a vertical slab of the plane.
 * Distances are kept squared: the smaller of two squares belongs to the smaller of two distances,
 * so no square root is needed to compare them.
 */
public final class ClosestPairOfPoints {
    private final TracedPlane plane;
    private final Tracer t;
    private double best = Double.POSITIVE_INFINITY; // the smallest squared distance measured so far
    private int first = -1; // the two points that are that far apart
    private int second = -1;

    public ClosestPairOfPoints(TracedPlane plane, Tracer t) {
        this.plane = plane;
        this.t = t;
    }

    /** The two points that are closest, once solve has run. */
    public int[] pair() {
        return new int[] {first, second};
    }

    /**
     * A square root by Newton's iteration, used only to draw the strip at its true width. The search
     * itself never needs one. It is written out, with a fixed number of steps, so that all four
     * languages of this site compute exactly the same number.
     */
    public static double squareRoot(double value) {
        if (value <= 0.0) {
            return 0.0;
        }
        double root = (value + 1.0) / 2.0; // never below the true root
        for (int step = 0; step < 40; step++) {
            root = (root + value / root) / 2.0;
        }
        return root;
    }

    /** Merge two lists of points that are each in order of y, as merge sort does. */
    private List<Integer> mergeByY(List<Integer> low, List<Integer> high) {
        List<Integer> merged = new ArrayList<>();
        int i = 0;
        int j = 0;
        while (i < low.size() && j < high.size()) {
            if (plane.y(high.get(j)) < plane.y(low.get(i))) {
                merged.add(high.get(j++));
            } else {
                merged.add(low.get(i++));
            }
        }
        merged.addAll(low.subList(i, low.size()));
        merged.addAll(high.subList(j, high.size()));
        return merged;
    }

    /** Measure one pair, and remember it if it is the closest so far. */
    private void measure(int a, int b) {
        plane.pair(a, b);
        double dx = plane.x(b) - plane.x(a);
        double dy = plane.y(b) - plane.y(a);
        double squared = dx * dx + dy * dy;
        if (squared < best) {
            best = squared;
            first = a;
            second = b;
            double[] from = {plane.x(a), plane.y(a)};
            double[] to = {plane.x(b), plane.y(b)};
            plane.path("closest pair", List.of(from, to), false, "path");
            t.set("best squared distance", squared);
        }
    }

    /** Show the vertical line that divides the slab being solved. */
    private void drawLine(double x) {
        double[] bottom = {x, plane.yMin()};
        double[] top = {x, plane.yMax()};
        plane.path("dividing line", List.of(bottom, top), false, "pivot");
    }

    /** Show the strip around the dividing line as a box from the bottom of the plane to the top. */
    private void drawStrip(double west, double east) {
        double low = plane.yMin();
        double high = plane.yMax();
        List<double[]> box = List.of(
                new double[] {west, low}, new double[] {east, low},
                new double[] {east, high}, new double[] {west, high});
        plane.path("strip", box, true, "frontier");
    }

    /** Find the closest pair among points lo..hi. Return those points in order of y. */
    public List<Integer> solve(int lo, int hi) {
        t.enter("closest", "lo", lo, "hi", hi);
        if (hi - lo < 3) {
            // Two or three points: measure every pair.
            for (int a = lo; a <= hi; a++) {
                for (int b = a + 1; b <= hi; b++) {
                    measure(a, b);
                }
            }
            List<Integer> few = new ArrayList<>();
            for (int p = lo; p <= hi; p++) {
                few.add(p);
            }
            few.sort(Comparator.comparingDouble(plane::y));
            t.exit();
            return few;
        }

        // Divide: a vertical line between the two middle points.
        int mid = (lo + hi) / 2;
        double line = (plane.x(mid) + plane.x(mid + 1)) / 2.0;
        drawLine(line);
        List<Integer> left = solve(lo, mid);
        List<Integer> right = solve(mid + 1, hi);
        List<Integer> byY = mergeByY(left, right);

        // Combine: a closer pair with one point on each side lies within the best distance of the line.
        drawLine(line);
        double reach = squareRoot(best);
        drawStrip(Math.max(line - reach, plane.x(lo)), Math.min(line + reach, plane.x(hi)));
        List<Integer> strip = new ArrayList<>();
        for (int p : byY) {
            if ((plane.x(p) - line) * (plane.x(p) - line) < best) {
                strip.add(p);
            }
        }
        if (strip.size() >= 2) {
            plane.markAll(strip, "active");
            for (int i = 0; i < strip.size(); i++) {
                // Going up the strip, stop at the first point too far above: the rest are farther still.
                for (int j = i + 1; j < strip.size(); j++) {
                    double rise = plane.y(strip.get(j)) - plane.y(strip.get(i));
                    if (rise * rise >= best) {
                        break;
                    }
                    measure(strip.get(i), strip.get(j));
                }
            }
            plane.markAll(strip, "idle");
        }
        t.exit();
        return byY;
    }

    /** Return the closest two of the points 0..count-1, which must be numbered from left to right. */
    public static int[] closestPair(TracedPlane plane, Tracer t, int count) {
        ClosestPairOfPoints search = new ClosestPairOfPoints(plane, t);
        if (count >= 2) {
            search.solve(0, count - 1);
            plane.path("dividing line", List.of(), false, null);
            plane.path("strip", List.of(), false, null);
            plane.mark(search.first, "path");
            plane.mark(search.second, "path");
        }
        return search.pair();
    }

    public static void run(Json input, Tracer t) {
        TracedPlane plane = t.plane("plane", input.get("plane"));
        // Sort by x first (by y where x is equal), so that a range of point numbers is a vertical slab.
        List<double[]> points = new ArrayList<>();
        for (Json point : input.get("points").asList()) {
            points.add(new double[] {point.get(0).asDouble(), point.get(1).asDouble()});
        }
        points.sort(Comparator.<double[]>comparingDouble(p -> p[0]).thenComparingDouble(p -> p[1]));
        for (int i = 0; i < points.size(); i++) {
            plane.add(points.get(i)[0], points.get(i)[1], String.valueOf(i), "dot");
        }
        t.note("Points are numbered left to right. Distances are compared squared, so no square root is needed");
        closestPair(plane, t, points.size());
    }
}
