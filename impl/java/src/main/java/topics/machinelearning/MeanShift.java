// Mean shift: move a window to the mean of the points inside it until it stops; where it stops is a peak of the density.
package topics.machinelearning;

import algoviz.Fmath;
import algoviz.Json;
import algoviz.TracedPlane;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class MeanShift {
    private MeanShift() {}

    private static final int SIDES = 32;

    /** A polygon of SIDES corners standing in for the window's edge. */
    private static List<double[]> circle(double x, double y, double radius) {
        List<double[]> corners = new ArrayList<>();
        for (int k = 0; k < SIDES; k++) {
            double angle = 2.0 * Fmath.PI * k / SIDES;
            corners.add(new double[] {x + radius * Fmath.cos(angle), y + radius * Fmath.sin(angle)});
        }
        return corners;
    }

    /** The density that a flat window climbs: every point within {@code reach} adds 1 - (distance / reach)². */
    public static double density(double[] xs, double[] ys, double reach, double x, double y) {
        double total = 0.0;
        for (int i = 0; i < xs.length; i++) {
            double dx = x - xs[i];
            double dy = y - ys[i];
            double closeness = 1.0 - (dx * dx + dy * dy) / (reach * reach);
            if (closeness > 0.0) {
                total += closeness;
            }
        }
        return total;
    }

    /** The mean of the points within {@code reach} of (x, y), and how many there are, as {x, y, count}. */
    public static double[] windowMean(double[] xs, double[] ys, double reach, double x, double y) {
        double sumX = 0.0;
        double sumY = 0.0;
        int count = 0;
        for (int i = 0; i < xs.length; i++) {
            double dx = xs[i] - x;
            double dy = ys[i] - y;
            if (dx * dx + dy * dy <= reach * reach) {
                sumX += xs[i];
                sumY += ys[i];
                count++;
            }
        }
        if (count == 0) {
            return new double[] {x, y, 0};
        }
        return new double[] {sumX / count, sumY / count, count};
    }

    /** Climb from every point in turn. Return the number of the peak each point climbs to. */
    public static List<Integer> meanShift(TracedPlane plane, Tracer t, List<Integer> points, double reach, int maxSteps) {
        double[] xs = new double[points.size()];
        double[] ys = new double[points.size()];
        for (int i = 0; i < points.size(); i++) {
            xs[i] = plane.x(points.get(i));
            ys[i] = plane.y(points.get(i));
        }
        List<Integer> peaks = new ArrayList<>();
        List<Integer> assignment = new ArrayList<>();
        for (int i = 0; i < points.size(); i++) {
            plane.mark(points.get(i), "active");
            double x = xs[i];
            double y = ys[i];
            int climber = plane.add(x, y, null, "diamond");
            plane.path("window", circle(x, y, reach), true, "active");
            plane.path("climb", List.<double[]>of(new double[] {x, y}), false, "path");
            for (int step = 1; step <= maxSteps; step++) {
                double[] next = windowMean(xs, ys, reach, x, y);
                t.set("in window", (int) next[2]);
                if (next[0] == x && next[1] == y) {
                    break; // the window is already centred on the mean of what it holds: a peak
                }
                x = next[0];
                y = next[1];
                plane.move(climber, x, y);
                plane.extend("climb", x, y);
                plane.path("window", circle(x, y, reach), true, "active");
            }

            // Peaks closer together than half a window are the same peak, reached by different routes.
            int found = -1;
            for (int k = 0; k < peaks.size(); k++) {
                double dx = plane.x(peaks.get(k)) - x;
                double dy = plane.y(peaks.get(k)) - y;
                if (found < 0 && dx * dx + dy * dy < reach * reach / 4.0) {
                    found = k;
                }
            }
            if (found < 0) {
                found = peaks.size();
                peaks.add(climber);
                plane.group(climber, found);
                t.set("peaks", peaks.size());
            } else {
                plane.remove(climber);
            }
            plane.mark(points.get(i), "idle");
            plane.group(points.get(i), found);
            assignment.add(found);
        }
        plane.path("window", List.of(), false, null);
        plane.path("climb", List.of(), false, null);
        return assignment;
    }

    public static void run(Json input, Tracer t) {
        t.legend("active", "Window");
        t.legend("path", "Climb");
        TracedPlane plane = t.plane("data", input.get("plane"));
        List<Json> given = input.get("points").asList();
        double[] xs = new double[given.size()];
        double[] ys = new double[given.size()];
        for (int i = 0; i < given.size(); i++) {
            xs[i] = given.get(i).get(0).asDouble();
            ys[i] = given.get(i).get(1).asDouble();
        }
        double reach = input.get("bandwidth").asDouble();
        plane.setField(31, 31, (x, y) -> density(xs, ys, reach, x, y), input.get("relief").asBoolean());
        List<Integer> points = new ArrayList<>();
        for (int i = 0; i < xs.length; i++) {
            points.add(plane.add(xs[i], ys[i]));
        }
        t.set("bandwidth", reach);
        meanShift(plane, t, points, reach, input.get("max_steps").asInt());
    }
}
