// 2-opt: improve a travelling-salesman tour by exchanging two of its edges, until no exchange helps.
package topics.optimization;

import algoviz.Json;
import algoviz.TracedPlane;
import algoviz.TracedPlot;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Collections;
import java.util.List;

public final class TwoOpt {
    private TwoOpt() {}

    // An exchange must save more than rounding error. Without this margin two tours of equal length
    // could be exchanged for one another for ever.
    private static final double MARGIN = 1e-9;

    /** City names: A, B, ..., Z, then A1, B1, ... */
    public static String name(int i) {
        String letter = String.valueOf((char) ('A' + i % 26));
        return i < 26 ? letter : letter + i / 26;
    }

    /**
     * The square root by Newton's iteration.
     *
     * <p>A tour's length is a sum of distances, so unlike most of geometry this needs real square roots.
     * Newton's iteration is written out, with a fixed number of steps, so that all four languages of
     * this site compute exactly the same lengths. In your own code, call Math.sqrt.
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

    /** The straight-line distance between every two of the cities 0..cities-1, worked out once. */
    public static double[][] distances(TracedPlane plane, int cities) {
        double[][] table = new double[cities][cities];
        for (int a = 0; a < cities; a++) {
            for (int b = 0; b < cities; b++) {
                double dx = plane.x(b) - plane.x(a);
                double dy = plane.y(b) - plane.y(a);
                table[a][b] = squareRoot(dx * dx + dy * dy);
            }
        }
        return table;
    }

    /** The length of the closed tour: every leg, and the leg from the last city back to the first. */
    public static double tourLength(List<Integer> tour, double[][] distance) {
        double total = 0.0;
        for (int i = 0; i < tour.size(); i++) {
            total += distance[tour.get(i)][tour.get((i + 1) % tour.size())];
        }
        return total;
    }

    /** The two ends of the leg from a to b, for drawing it. */
    private static List<double[]> edge(TracedPlane plane, int a, int b) {
        return List.of(new double[] {plane.x(a), plane.y(a)}, new double[] {plane.x(b), plane.y(b)});
    }

    /** Where the cities of the tour are, in the order they are visited. */
    private static List<double[]> route(TracedPlane plane, List<Integer> tour) {
        List<double[]> positions = new ArrayList<>();
        for (int city : tour) {
            positions.add(new double[] {plane.x(city), plane.y(city)});
        }
        return positions;
    }

    /** Add the tour's length after this many exchanges to the chart. */
    private static void record(TracedPlot chart, Tracer t, int exchanges, double length) {
        chart.add("length", exchanges, length);
        t.set("tour length", length);
    }

    /** Shorten the tour in place until no exchange of two edges shortens it further. */
    public static void twoOpt(TracedPlane plane, TracedPlot chart, Tracer t, List<Integer> tour, double[][] distance) {
        int n = tour.size();
        int exchanges = 0;
        record(chart, t, exchanges, tourLength(tour, distance));
        int sweep = 0;
        boolean improved = true;
        while (improved) {
            improved = false;
            sweep++;
            t.set("sweep", sweep);
            for (int i = 0; i < n - 2; i++) {
                plane.path("first edge", edge(plane, tour.get(i), tour.get(i + 1)), false, "active");
                for (int j = i + 2; j < n; j++) {
                    if (i == 0 && j == n - 1) {
                        continue; // these two edges meet at the first city: there is nothing to exchange
                    }
                    int a = tour.get(i);
                    int b = tour.get(i + 1);
                    int c = tour.get(j);
                    int d = tour.get((j + 1) % n);
                    plane.path("second edge", edge(plane, c, d), false, "active");
                    // Replace the edges a-b and c-d by a-c and b-d: is that shorter?
                    double saving = distance[a][b] + distance[c][d] - (distance[a][c] + distance[b][d]);
                    if (saving > MARGIN) {
                        // The exchange reverses the part of the tour from b to c.
                        Collections.reverse(tour.subList(i + 1, j + 1));
                        improved = true;
                        exchanges++;
                        plane.path("tour", route(plane, tour), true, null);
                        plane.path("first edge", edge(plane, a, c), false, "active");
                        plane.path("second edge", edge(plane, b, d), false, "active");
                        record(chart, t, exchanges, tourLength(tour, distance));
                    }
                }
            }
        }
        t.note("A whole sweep found no exchange that shortens the tour: it is 2-optimal");
        plane.path("first edge", List.of(), false, null);
        plane.path("second edge", List.of(), false, null);
        plane.path("tour", route(plane, tour), true, "done");
    }

    public static void run(Json input, Tracer t) {
        TracedPlane plane = t.plane("plane", input.get("plane"));
        List<Integer> tour = new ArrayList<>(); // in the order given
        for (Json city : input.get("cities").asList()) {
            tour.add(plane.add(city.get(0).asDouble(), city.get(1).asDouble(), name(tour.size()), "dot"));
        }
        plane.path("tour", route(plane, tour), true, null);
        TracedPlot chart = t.plot("tour length", List.of("length"), "exchanges", "length");
        twoOpt(plane, chart, t, tour, distances(plane, tour.size()));
    }
}
