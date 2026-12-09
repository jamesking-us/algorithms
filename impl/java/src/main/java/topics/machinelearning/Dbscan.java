// DBSCAN: grow each cluster outward from points with enough close neighbours; what no cluster reaches is noise.
package topics.machinelearning;

import algoviz.Fmath;
import algoviz.Json;
import algoviz.TracedPlane;
import algoviz.TracedQueue;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;

/** One run of DBSCAN over the points of a plane. */
public final class Dbscan {
    public static final int UNVISITED = -2;
    public static final int NOISE = -1;

    private final TracedPlane plane;
    private final TracedQueue queue;
    private final Tracer t;
    private final List<Integer> points;
    private final double eps;
    private final int minPoints;
    private final int[] labels; // the cluster of each point, or NOISE
    private final boolean[] core;
    private int clusters = 0;

    public Dbscan(TracedPlane plane, TracedQueue queue, Tracer t, List<Integer> points, double eps, int minPoints) {
        this.plane = plane;
        this.queue = queue;
        this.t = t;
        this.points = points;
        this.eps = eps;
        this.minPoints = minPoints;
        this.labels = new int[points.size()];
        Arrays.fill(labels, UNVISITED);
        this.core = new boolean[points.size()];
    }

    /** Every point within eps of point p, p itself included, in input order. */
    public static List<Integer> neighbours(TracedPlane plane, List<Integer> points, int p, double eps) {
        List<Integer> near = new ArrayList<>();
        for (int q = 0; q < points.size(); q++) {
            double dx = plane.x(points.get(q)) - plane.x(points.get(p));
            double dy = plane.y(points.get(q)) - plane.y(points.get(p));
            if (dx * dx + dy * dy <= eps * eps) {
                near.add(q);
            }
        }
        return near;
    }

    /** Positions around a circle, close enough together to draw it. */
    private static List<double[]> circle(double cx, double cy, double radius) {
        final int sides = 40;
        List<double[]> around = new ArrayList<>();
        for (int s = 0; s < sides; s++) {
            double angle = 2.0 * Fmath.PI * s / sides;
            around.add(new double[] {cx + radius * Fmath.cos(angle), cy + radius * Fmath.sin(angle)});
        }
        return around;
    }

    public boolean isCore(int p) {
        return core[p];
    }

    /** Count the points within eps of p. With at least minPoints, p is a core point: return them. Otherwise null. */
    private List<Integer> denseAround(int p) {
        int centre = points.get(p);
        String reach = "reach of point " + p;
        plane.path(reach, circle(plane.x(centre), plane.y(centre), eps), true, null);
        List<Integer> near = neighbours(plane, points, p, eps);
        t.set("neighbours", near.size());
        if (near.size() < minPoints) {
            plane.path(reach, List.of(), false, null);
            return null;
        }
        core[p] = true;
        return near;
    }

    /** The neighbours of a core point belong to its cluster. Those not seen before will be examined in turn. */
    private void claim(List<Integer> near, int cluster) {
        for (int q : near) {
            if (labels[q] == NOISE) {
                // Seen before and found not to be a core point: it joins as a border point, and the search stops there.
                labels[q] = cluster;
                plane.mark(points.get(q), "idle");
                plane.group(points.get(q), cluster);
            } else if (labels[q] == UNVISITED) {
                labels[q] = cluster;
                plane.group(points.get(q), cluster);
                plane.mark(points.get(q), "frontier");
                queue.push(q);
            }
        }
    }

    /** Label every point with the number of its cluster, or with NOISE. */
    public int[] cluster() {
        for (int p = 0; p < points.size(); p++) {
            if (labels[p] != UNVISITED) {
                continue;
            }
            List<Integer> near = denseAround(p);
            if (near == null) {
                labels[p] = NOISE; // for now: a cluster found later may still reach it
                plane.mark(points.get(p), "rejected");
                continue;
            }
            // A core point that belongs to no cluster yet starts a new one.
            int cluster = clusters;
            clusters++;
            t.set("clusters", clusters);
            labels[p] = cluster;
            plane.group(points.get(p), cluster);
            claim(near, cluster);
            while (!queue.isEmpty()) {
                int q = queue.pop();
                plane.mark(points.get(q), "idle");
                near = denseAround(q);
                if (near != null) {
                    claim(near, cluster); // a core point: the cluster grows through it
                }
            }
        }
        return labels;
    }

    public static void run(Json input, Tracer t) {
        TracedPlane plane = t.plane("data", input.get("plane"));
        List<Integer> points = new ArrayList<>();
        for (Json item : input.get("points").asList()) {
            points.add(plane.add(item.get(0).asDouble(), item.get(1).asDouble()));
        }
        TracedQueue queue = t.queue("to visit");
        double eps = input.get("eps").asDouble();
        int minPoints = input.get("min_points").asInt();
        t.set("eps", eps);
        t.set("min_points", minPoints);
        Dbscan search = new Dbscan(plane, queue, t, points, eps, minPoints);
        int[] labels = search.cluster();
        int core = 0;
        int border = 0;
        int noise = 0;
        for (int p = 0; p < points.size(); p++) {
            if (search.isCore(p)) {
                core++;
            } else if (labels[p] == NOISE) {
                noise++;
            } else {
                border++;
            }
        }
        t.set("neighbours", null);
        t.set("core points", core);
        t.set("border points", border);
        t.set("noise points", noise);
    }
}
