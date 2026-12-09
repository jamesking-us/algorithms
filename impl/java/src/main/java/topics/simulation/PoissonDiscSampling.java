// Poisson-disc sampling (Bridson's algorithm): random points, no two closer than r, packed until no more fit.
//
// An active list holds the points that may still have room around them. Repeatedly pick one at random and throw
// up to k candidates into the ring between r and 2r around it. A candidate is kept if no point lies within r of
// it; then it becomes active too. If all k candidates fail, the point is retired. A background grid of cells of
// side r / sqrt(2) holds at most one point per cell, so checking a candidate means looking at the 5 by 5 cells
// around it, not at every point.
package topics.simulation;

import algoviz.Fmath;
import algoviz.Json;
import algoviz.Prng;
import algoviz.TracedGrid;
import algoviz.TracedPlane;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.Collections;
import java.util.List;

public final class PoissonDiscSampling {
    private PoissonDiscSampling() {}

    private static final double TAU = 6.283185307179586;
    private static final double SQRT2 = 1.4142135623730951;

    /** Twenty-four points round a circle. */
    static List<double[]> ring(double x, double y, double radius) {
        List<double[]> points = new ArrayList<>();
        for (int k = 0; k < 24; k++) {
            points.add(new double[] {x + radius * Fmath.cos(TAU * k / 24), y + radius * Fmath.sin(TAU * k / 24)});
        }
        return points;
    }

    private static final class Sampler {
        private final TracedPlane plane;
        private final TracedGrid background;
        private final double radius;
        private final double cell;
        private final int[][] owner; // owner[j][i]: the point in a cell

        Sampler(TracedPlane plane, TracedGrid background, double radius, double cell) {
            this.plane = plane;
            this.background = background;
            this.radius = radius;
            this.cell = cell;
            this.owner = new int[background.rows()][background.cols()];
            for (int[] row : owner) {
                Arrays.fill(row, -1);
            }
        }

        /** The background cell {column i, row j counted from the bottom} that holds the position. */
        private int[] cellOf(double x, double y) {
            return new int[] {(int) ((x - plane.xMin()) / cell), (int) ((y - plane.yMin()) / cell)};
        }

        /** A point closer than r to (x, y), or -1. Only the 5 by 5 cells around its cell can hold one. */
        int conflict(double x, double y) {
            int[] ij = cellOf(x, y);
            int i = ij[0];
            int j = ij[1];
            for (int jj = Math.max(j - 2, 0); jj < Math.min(j + 3, owner.length); jj++) {
                for (int ii = Math.max(i - 2, 0); ii < Math.min(i + 3, owner[0].length); ii++) {
                    int q = owner[jj][ii];
                    if (q >= 0) {
                        double dx = plane.x(q) - x;
                        double dy = plane.y(q) - y;
                        if (dx * dx + dy * dy < radius * radius) {
                            return q;
                        }
                    }
                }
            }
            return -1;
        }

        /** Add a point, record it in its background cell and make it active. */
        int keep(double x, double y) {
            int p = plane.add(x, y);
            int[] ij = cellOf(x, y);
            owner[ij[1]][ij[0]] = p;
            background.set(background.rows() - 1 - ij[1], ij[0], p); // the grid's top row is the top of the plane
            plane.mark(p, "frontier");
            return p;
        }
    }

    /** Bridson's algorithm. Returns the points, in the order they were kept. */
    static List<Integer> poissonDisc(TracedPlane plane, TracedGrid background, Tracer t, double radius, int tries,
                                     Prng prng) {
        Sampler sampler = new Sampler(plane, background, radius, radius / SQRT2);
        double width = plane.xMax() - plane.xMin();
        double height = plane.yMax() - plane.yMin();
        double x = plane.xMin() + prng.nextDouble() * width;
        double y = plane.yMin() + prng.nextDouble() * height;
        List<Integer> points = new ArrayList<>();
        points.add(sampler.keep(x, y));
        List<Integer> active = new ArrayList<>(points);
        t.set("active", active.size());
        while (!active.isEmpty()) {
            int k = prng.nextInt(active.size());
            int p = active.get(k);
            plane.mark(p, "active");
            plane.path("inner", ring(plane.x(p), plane.y(p), radius), true, "active");
            plane.path("outer", ring(plane.x(p), plane.y(p), 2.0 * radius), true, "active");
            boolean found = false;
            List<Integer> thrown = new ArrayList<>(); // candidates that failed, removed together at the end of the round
            for (int attempt = 0; attempt < tries; attempt++) {
                double angle = TAU * prng.nextDouble();
                double distance = radius * (1.0 + prng.nextDouble());
                x = plane.x(p) + distance * Fmath.cos(angle);
                y = plane.y(p) + distance * Fmath.sin(angle);
                if (!(plane.xMin() <= x && x < plane.xMax() && plane.yMin() <= y && y < plane.yMax())) {
                    continue; // outside the plane: a wasted try
                }
                int q = sampler.conflict(x, y);
                if (q < 0) {
                    points.add(sampler.keep(x, y));
                    active.add(points.get(points.size() - 1));
                    found = true;
                    break;
                }
                int candidate = plane.add(x, y);
                plane.pair(candidate, q); // too close to q
                thrown.add(candidate);
            }
            if (!thrown.isEmpty()) {
                plane.removeAll(thrown);
            }
            if (found) {
                plane.mark(p, "frontier");
            } else {
                active.set(k, active.get(active.size() - 1)); // no room around p: retire it
                active.remove(active.size() - 1);
                plane.mark(p, "done");
            }
            t.set("active", active.size());
            t.set("points", points.size());
        }
        plane.path("inner", List.of(), false, null);
        plane.path("outer", List.of(), false, null);
        return points;
    }

    public static void run(Json input, Tracer t) {
        t.legend("frontier", "Active");
        t.legend("active", "Throwing around this point");
        t.legend("done", "Retired: no room left");
        TracedPlane plane = t.plane("plane", input.get("plane"));
        double radius = input.get("radius").asDouble();
        int tries = input.get("tries").asInt();
        double cell = radius / SQRT2;
        int cols = (int) ((plane.xMax() - plane.xMin()) / cell) + 1;
        int rows = (int) ((plane.yMax() - plane.yMin()) / cell) + 1;
        String row = "\"" + ".".repeat(cols) + "\"";
        TracedGrid background = t.grid("background",
                Json.parse("{\"cells\": [" + String.join(", ", Collections.nCopies(rows, row)) + "]}"));
        t.set("r", radius);
        t.set("k", tries);
        poissonDisc(plane, background, t, radius, tries, new Prng(input.get("seed").asLong()));
    }
}
