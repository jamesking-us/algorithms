// k-nearest neighbours: classify a new point by a vote among the k labelled points closest to it.
package topics.machinelearning;

import algoviz.Fmath;
import algoviz.Json;
import algoviz.TracedPlane;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Collections;
import java.util.List;

public final class KNearestNeighbours {
    private KNearestNeighbours() {}

    /** The squared straight-line distance between two points of the plane. */
    private static double squaredDistance(TracedPlane plane, int a, int b) {
        double dx = plane.x(a) - plane.x(b);
        double dy = plane.y(a) - plane.y(b);
        return dx * dx + dy * dy;
    }

    /** The indices of the k points nearest the query, nearest first. Of two equally near, the earlier comes first. */
    public static List<Integer> kNearest(TracedPlane plane, int query, List<Integer> points, int k) {
        List<Integer> nearest = new ArrayList<>();
        List<Double> distances = new ArrayList<>();
        for (int i = 0; i < points.size(); i++) {
            plane.pair(query, points.get(i));
            double distance = squaredDistance(plane, query, points.get(i));
            // Find where this point belongs among the nearest found so far.
            int place = nearest.size();
            while (place > 0 && distance < distances.get(place - 1)) {
                place--;
            }
            if (place < k) {
                nearest.add(place, i);
                distances.add(place, distance);
                plane.mark(points.get(i), "frontier");
                if (nearest.size() > k) {
                    plane.mark(points.get(nearest.get(k)), "idle");
                    nearest.remove(k);
                    distances.remove(k);
                }
            }
        }
        return nearest;
    }

    /** Positions around a circle, close enough together to draw it. */
    private static List<double[]> circle(double cx, double cy, double radius) {
        final int sides = 48;
        List<double[]> around = new ArrayList<>();
        for (int s = 0; s < sides; s++) {
            double angle = 2.0 * Fmath.PI * s / sides;
            around.add(new double[] {cx + radius * Fmath.cos(angle), cy + radius * Fmath.sin(angle)});
        }
        return around;
    }

    /** Return the class most common among the k nearest points. A tie goes to the tied class with the nearest point. */
    public static int classify(TracedPlane plane, Tracer t, int query, List<Integer> points, List<Integer> labels, int k) {
        List<Integer> neighbours = kNearest(plane, query, points, k);
        int farthest = points.get(neighbours.get(neighbours.size() - 1));
        double reach = Math.sqrt(squaredDistance(plane, query, farthest));
        plane.path("reach", circle(plane.x(query), plane.y(query), reach), true, null);
        List<Integer> marked = new ArrayList<>();
        for (int i : neighbours) {
            marked.add(points.get(i));
        }
        plane.markAll(marked, "idle");

        int[] votes = new int[Collections.max(labels) + 1];
        for (int i : neighbours) {
            plane.probe(points.get(i));
            votes[labels.get(i)]++;
            t.set("votes for group " + (labels.get(i) + 1), votes[labels.get(i)]);
        }

        int winner = labels.get(neighbours.get(0));
        for (int i : neighbours) { // nearest first, so on equal votes the nearer class is kept
            if (votes[labels.get(i)] > votes[winner]) {
                winner = labels.get(i);
            }
        }
        plane.group(query, winner);
        return winner;
    }

    public static void run(Json input, Tracer t) {
        TracedPlane plane = t.plane("data", input.get("plane"));
        List<Integer> points = new ArrayList<>();
        List<Integer> labels = new ArrayList<>();
        for (Json item : input.get("points").asList()) {
            int label = item.get(2).asInt();
            int point = plane.add(item.get(0).asDouble(), item.get(1).asDouble());
            plane.group(point, label);
            points.add(point);
            labels.add(label);
        }
        Json at = input.get("query");
        int query = plane.add(at.get(0).asDouble(), at.get(1).asDouble(), "query", "diamond");
        int k = input.get("k").asInt();
        t.set("k", k);
        classify(plane, t, query, points, labels, k);
    }
}
