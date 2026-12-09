// Principal component analysis: find the direction along which the data varies most, and measure every point along it.
package topics.machinelearning;

import algoviz.Json;
import algoviz.TracedPlane;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class PrincipalComponentAnalysis {
    private PrincipalComponentAnalysis() {}

    /** The covariance matrix [[xx, xy], [xy, yy]], as its three different entries. */
    public record Covariance(double xx, double xy, double yy) {}

    /** Move the data so that its mean sits at the origin: PCA is about spread, not position. */
    public static void centre(TracedPlane plane, List<Integer> points) {
        double sumX = 0.0;
        double sumY = 0.0;
        for (int p : points) {
            sumX += plane.x(p);
            sumY += plane.y(p);
        }
        double meanX = sumX / points.size();
        double meanY = sumY / points.size();
        int mean = plane.add(meanX, meanY, "mean", "diamond");
        for (int p : points) {
            plane.move(p, plane.x(p) - meanX, plane.y(p) - meanY);
        }
        plane.move(mean, 0.0, 0.0);
    }

    /** The covariance matrix of centred data. */
    public static Covariance covariance(TracedPlane plane, List<Integer> points) {
        double xx = 0.0;
        double xy = 0.0;
        double yy = 0.0;
        for (int p : points) {
            xx += plane.x(p) * plane.x(p);
            xy += plane.x(p) * plane.y(p);
            yy += plane.y(p) * plane.y(p);
        }
        int divisor = Math.max(points.size() - 1, 1);
        return new Covariance(xx / divisor, xy / divisor, yy / divisor);
    }

    /** The variance of the data measured along the unit vector v: v · (C v). */
    public static double varianceAlong(Covariance c, double vx, double vy) {
        return vx * (c.xx() * vx + c.xy() * vy) + vy * (c.xy() * vx + c.yy() * vy);
    }

    /** Two ends of the line through the origin along (vx, vy), far enough apart to cross the whole plane. */
    private static List<double[]> lineThroughOrigin(TracedPlane plane, double vx, double vy) {
        double reach = (plane.xMax() - plane.xMin()) + (plane.yMax() - plane.yMin());
        return List.of(new double[] {-reach * vx, -reach * vy}, new double[] {reach * vx, reach * vy});
    }

    /**
     * Power iteration: multiply a vector by the matrix and rescale it to length 1, until it stops turning.
     *
     * <p>Each multiplication stretches the vector most along the direction of greatest variance, so
     * that direction takes over. Returns the unit vector it settles on, as {x, y}.
     */
    public static double[] firstComponent(
            TracedPlane plane, Tracer t, Covariance c, double startX, double startY, int maxIterations, double tolerance) {
        double length = Math.sqrt(startX * startX + startY * startY);
        double vx = startX / length;
        double vy = startY / length;
        plane.path("direction", lineThroughOrigin(plane, vx, vy), false, null);
        t.set("variance along it", varianceAlong(c, vx, vy));
        for (int iteration = 1; iteration <= maxIterations; iteration++) {
            double wx = c.xx() * vx + c.xy() * vy;
            double wy = c.xy() * vx + c.yy() * vy;
            length = Math.sqrt(wx * wx + wy * wy);
            if (length == 0.0) {
                break; // no variance in this direction at all: nothing to follow
            }
            wx /= length;
            wy /= length;
            double turned = (wx - vx) * (wx - vx) + (wy - vy) * (wy - vy);
            vx = wx;
            vy = wy;
            t.set("iteration", iteration);
            plane.path("direction", lineThroughOrigin(plane, vx, vy), false, null);
            t.set("variance along it", varianceAlong(c, vx, vy));
            if (turned < tolerance * tolerance) {
                break;
            }
        }
        return new double[] {vx, vy};
    }

    /** Replace each point by the nearest point of the line: one coordinate along v instead of two. */
    public static List<Double> project(TracedPlane plane, List<Integer> points, double vx, double vy) {
        List<Double> scores = new ArrayList<>();
        for (int p : points) {
            double along = plane.x(p) * vx + plane.y(p) * vy;
            plane.move(p, along * vx, along * vy);
            scores.add(along);
        }
        return scores;
    }

    public static void run(Json input, Tracer t) {
        TracedPlane plane = t.plane("data", input.get("plane"));
        List<Integer> points = new ArrayList<>();
        for (Json item : input.get("points").asList()) {
            points.add(plane.add(item.get(0).asDouble(), item.get(1).asDouble()));
        }
        centre(plane, points);
        Covariance c = covariance(plane, points);
        t.set("variance of x", c.xx());
        t.set("variance of y", c.yy());
        t.set("covariance", c.xy());
        Json start = input.get("start");
        double[] v = firstComponent(
                plane, t, c, start.get(0).asDouble(), start.get(1).asDouble(), input.get("max_iterations").asInt(),
                input.get("tolerance").asDouble());
        project(plane, points, v[0], v[1]);
        if (c.xx() + c.yy() > 0.0) {
            t.set("share of variance kept", varianceAlong(c, v[0], v[1]) / (c.xx() + c.yy()));
        }
    }
}
