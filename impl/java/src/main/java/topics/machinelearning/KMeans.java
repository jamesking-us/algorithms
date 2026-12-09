// k-means: split points into k groups by moving each group's centroid to the mean of its points.
package topics.machinelearning;

import algoviz.Json;
import algoviz.Prng;
import algoviz.TracedPlane;
import algoviz.TracedPlot;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;

public final class KMeans {
    private KMeans() {}

    /** The squared straight-line distance between two points of the plane. */
    private static double squaredDistance(TracedPlane plane, int a, int b) {
        double dx = plane.x(a) - plane.x(b);
        double dy = plane.y(a) - plane.y(b);
        return dx * dx + dy * dy;
    }

    /** Initialisation: start each centroid on a different data point, chosen at random. */
    public static List<Integer> chooseCentroids(TracedPlane plane, List<Integer> points, int k, Prng prng) {
        List<Integer> order = new ArrayList<>();
        for (int i = 0; i < points.size(); i++) {
            order.add(i);
        }
        prng.shuffle(order);
        List<Integer> centroids = new ArrayList<>();
        for (int c = 0; c < k; c++) {
            int start = points.get(order.get(c));
            int centroid = plane.add(plane.x(start), plane.y(start), "centre " + (c + 1), "diamond");
            plane.group(centroid, c);
            centroids.add(centroid);
        }
        return centroids;
    }

    /** The index of the centroid closest to the point; the earliest one if several are equally close. */
    private static int nearest(TracedPlane plane, int point, List<Integer> centroids) {
        int best = 0;
        double bestDistance = 0.0;
        for (int c = 0; c < centroids.size(); c++) {
            plane.pair(point, centroids.get(c));
            double distance = squaredDistance(plane, point, centroids.get(c));
            if (c == 0 || distance < bestDistance) {
                best = c;
                bestDistance = distance;
            }
        }
        return best;
    }

    /** What k-means reduces: the sum of squared distances from every point to its own centroid. */
    private static double totalError(TracedPlane plane, List<Integer> points, List<Integer> centroids, int[] assignment) {
        double total = 0.0;
        for (int i = 0; i < points.size(); i++) {
            total += squaredDistance(plane, points.get(i), centroids.get(assignment[i]));
        }
        return total;
    }

    /** Move the centroids until no point changes group. Return the group of each point. */
    public static int[] kMeans(TracedPlane plane, TracedPlot chart, Tracer t, List<Integer> points,
            List<Integer> centroids, int maxRounds) {
        int[] assignment = new int[points.size()];
        Arrays.fill(assignment, -1);
        for (int round = 1; round <= maxRounds; round++) {
            t.set("round", round);
            // Assignment step: every point joins the group of its nearest centroid.
            int changed = 0;
            for (int i = 0; i < points.size(); i++) {
                int group = nearest(plane, points.get(i), centroids);
                if (group != assignment[i]) {
                    assignment[i] = group;
                    plane.group(points.get(i), group);
                    changed++;
                }
            }
            t.set("changed", changed);
            chart.add("error", round, totalError(plane, points, centroids, assignment));
            if (changed == 0) {
                t.note("No point changed group, so no centroid will move: finished");
                break;
            }

            // Update step: every centroid moves to the mean of its group.
            for (int c = 0; c < centroids.size(); c++) {
                double sumX = 0.0;
                double sumY = 0.0;
                int count = 0;
                for (int i = 0; i < points.size(); i++) {
                    if (assignment[i] == c) {
                        sumX += plane.x(points.get(i));
                        sumY += plane.y(points.get(i));
                        count++;
                    }
                }
                if (count == 0) {
                    continue; // a centroid that lost all its points stays where it is
                }
                double meanX = sumX / count;
                double meanY = sumY / count;
                if (meanX != plane.x(centroids.get(c)) || meanY != plane.y(centroids.get(c))) {
                    plane.move(centroids.get(c), meanX, meanY);
                }
            }
        }
        return assignment;
    }

    public static void run(Json input, Tracer t) {
        TracedPlane plane = t.plane("data", input.get("plane"));
        List<Integer> points = new ArrayList<>();
        for (Json point : input.get("points").asList()) {
            points.add(plane.add(point.get(0).asDouble(), point.get(1).asDouble()));
        }
        TracedPlot chart = t.plot("error", List.of("error"), "round", "squared distance");
        List<Integer> centroids = chooseCentroids(plane, points, input.get("k").asInt(), new Prng(input.get("seed").asLong()));
        kMeans(plane, chart, t, points, centroids, input.get("max_rounds").asInt());
    }
}
