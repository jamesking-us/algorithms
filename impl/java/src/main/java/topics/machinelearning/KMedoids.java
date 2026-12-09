// k-medoids (PAM): pick k of the points as centres, then keep making the one swap of a centre for a point that lowers the total distance most.
package topics.machinelearning;

import algoviz.Json;
import algoviz.Prng;
import algoviz.TracedPlane;
import algoviz.TracedPlot;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;

public final class KMedoids {
    private KMedoids() {}

    /** Manhattan distance: k-medoids works with any measure of dissimilarity, and this one needs no square root. */
    private static double distance(TracedPlane plane, int a, int b) {
        return Math.abs(plane.x(a) - plane.x(b)) + Math.abs(plane.y(a) - plane.y(b));
    }

    /** The index of the medoid closest to the point; the earliest one if several are equally close. */
    private static int nearest(TracedPlane plane, int point, List<Integer> medoids) {
        int best = 0;
        for (int c = 1; c < medoids.size(); c++) {
            if (distance(plane, point, medoids.get(c)) < distance(plane, point, medoids.get(best))) {
                best = c;
            }
        }
        return best;
    }

    /** What PAM reduces: the sum of the distances from every point to its nearest medoid. */
    private static double totalCost(TracedPlane plane, List<Integer> points, List<Integer> medoids) {
        double total = 0.0;
        for (int p : points) {
            total += distance(plane, p, medoids.get(nearest(plane, p, medoids)));
        }
        return total;
    }

    /** Make the best improving swap until none improves. Return the medoids. */
    public static List<Integer> kMedoids(TracedPlane plane, TracedPlot chart, Tracer t, List<Integer> points,
            List<Integer> medoids, List<Integer> markers, int maxSwaps) {
        int[] groups = new int[points.size()];
        Arrays.fill(groups, -1);
        for (int swap = 0; swap <= maxSwaps; swap++) {
            // Everyone joins the nearest medoid; show the total distance this costs.
            for (int i = 0; i < points.size(); i++) {
                int group = nearest(plane, points.get(i), medoids);
                if (group != groups[i]) {
                    groups[i] = group;
                    plane.group(points.get(i), group);
                }
            }
            double cost = totalCost(plane, points, medoids);
            t.set("cost", cost);
            chart.add("cost", swap, cost);
            if (swap == maxSwaps) {
                break;
            }

            // Try every swap of a medoid for a point that is not one, and remember the cheapest.
            double bestCost = cost;
            int bestC = -1;
            int bestPoint = -1;
            for (int c = 0; c < medoids.size(); c++) {
                for (int p : points) {
                    if (medoids.contains(p)) {
                        continue;
                    }
                    plane.pair(medoids.get(c), p);
                    List<Integer> trial = new ArrayList<>(medoids);
                    trial.set(c, p);
                    double trialCost = totalCost(plane, points, trial);
                    t.set("candidate cost", trialCost);
                    if (trialCost < bestCost) {
                        bestCost = trialCost;
                        bestC = c;
                        bestPoint = p;
                    }
                }
            }
            t.set("candidate cost", null);
            if (bestC < 0) {
                t.note("No swap lowers the total distance: finished");
                break;
            }
            medoids.set(bestC, bestPoint);
            plane.move(markers.get(bestC), plane.x(bestPoint), plane.y(bestPoint));
        }
        return medoids;
    }

    public static void run(Json input, Tracer t) {
        TracedPlane plane = t.plane("data", input.get("plane"));
        List<Integer> points = new ArrayList<>();
        for (Json at : input.get("points").asList()) {
            points.add(plane.add(at.get(0).asDouble(), at.get(1).asDouble()));
        }
        TracedPlot chart = t.plot("cost", List.of("cost"), "swap", "total distance");

        // Start from k different points chosen at random.
        List<Integer> order = new ArrayList<>();
        for (int i = 0; i < points.size(); i++) {
            order.add(i);
        }
        new Prng(input.get("seed").asLong()).shuffle(order);
        List<Integer> medoids = new ArrayList<>();
        List<Integer> markers = new ArrayList<>();
        int k = input.get("k").asInt();
        for (int c = 0; c < k; c++) {
            int medoid = points.get(order.get(c));
            medoids.add(medoid);
            int marker = plane.add(plane.x(medoid), plane.y(medoid), "medoid " + (c + 1), "diamond");
            plane.group(marker, c);
            markers.add(marker);
        }
        kMedoids(plane, chart, t, points, medoids, markers, input.get("max_swaps").asInt());
    }
}
