// Linear discriminant analysis: the direction that best separates two classes, and a threshold on it.
//
// Fisher's idea: project the points onto a line so that the two class means land far apart while each class
// stays tightly packed. That direction is w = S_w^-1 (mean B - mean A), where S_w, the within-class scatter,
// adds up how each class spreads around its own mean. A point is put in class B when its projection lies past
// the midpoint of the two projected means. Principal component analysis, which ignores the classes, is drawn
// for comparison: it follows the spread of all the points, which need not separate them at all.
package topics.machinelearning;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.TracedPlane;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class LinearDiscriminantAnalysis {
    private LinearDiscriminantAnalysis() {}

    private static final String[] NAMES = {"A", "B"};

    /** The symmetric scatter matrix [[xx, xy], [xy, yy]], as its three different entries. */
    public record Scatter(double xx, double xy, double yy) {}

    /** The mean of the points of class k, as {x, y}. */
    public static double[] classMean(TracedPlane plane, List<Integer> points, List<Integer> labels, int k) {
        double sumX = 0.0;
        double sumY = 0.0;
        int count = 0;
        for (int i = 0; i < points.size(); i++) {
            if (labels.get(i) == k) {
                sumX += plane.x(points.get(i));
                sumY += plane.y(points.get(i));
                count++;
            }
        }
        return new double[] {sumX / count, sumY / count};
    }

    /** S_w: for every point, the outer product of its offset from its own class mean, summed. */
    public static Scatter withinScatter(
            TracedPlane plane, TracedGrid scatter, List<Integer> points, List<Integer> labels, double[][] means) {
        double xx = 0.0;
        double xy = 0.0;
        double yy = 0.0;
        for (int i = 0; i < points.size(); i++) {
            double[] mean = means[labels.get(i)];
            double dx = plane.x(points.get(i)) - mean[0];
            double dy = plane.y(points.get(i)) - mean[1];
            xx += dx * dx;
            xy += dx * dy;
            yy += dy * dy;
        }
        scatter.setReal(0, 0, xx);
        scatter.setReal(0, 1, xy);
        scatter.setReal(1, 0, xy);
        scatter.setReal(1, 1, yy);
        return new Scatter(xx, xy, yy);
    }

    /**
     * w = S_w^-1 d for the difference d of the means, scaled to length 1. The inverse of [[a, b], [b, c]] is
     * [[c, -b], [-b, a]] / (a c - b^2). If S_w cannot be inverted (every class lies on a line), the difference
     * of the means itself is used.
     */
    public static double[] fisherDirection(Scatter s, double dx, double dy) {
        double det = s.xx() * s.yy() - s.xy() * s.xy();
        double wx = dx;
        double wy = dy;
        if (det > 0.0) {
            wx = (s.yy() * dx - s.xy() * dy) / det;
            wy = (s.xx() * dy - s.xy() * dx) / det;
        }
        double length = Math.sqrt(wx * wx + wy * wy);
        if (length == 0.0) {
            return new double[] {1.0, 0.0};
        }
        return new double[] {wx / length, wy / length};
    }

    /**
     * The direction of greatest spread of all the points together, ignoring the classes. For the covariance
     * [[a, b], [b, c]] the largest eigenvalue is m + sqrt(((a - c) / 2)^2 + b^2) with m = (a + c) / 2, and
     * (b, lambda - a) or (lambda - c, b) points along it.
     */
    public static double[] principalDirection(TracedPlane plane, List<Integer> points) {
        double sumX = 0.0;
        double sumY = 0.0;
        for (int p : points) {
            sumX += plane.x(p);
            sumY += plane.y(p);
        }
        double meanX = sumX / points.size();
        double meanY = sumY / points.size();
        double a = 0.0;
        double b = 0.0;
        double c = 0.0;
        for (int p : points) {
            double dx = plane.x(p) - meanX;
            double dy = plane.y(p) - meanY;
            a += dx * dx;
            b += dx * dy;
            c += dy * dy;
        }
        double half = (a - c) / 2.0;
        double largest = (a + c) / 2.0 + Math.sqrt(half * half + b * b);
        double vx = a >= c ? largest - c : b;
        double vy = a >= c ? b : largest - a;
        double length = Math.sqrt(vx * vx + vy * vy);
        if (length == 0.0) {
            return new double[] {1.0, 0.0};
        }
        return new double[] {vx / length, vy / length};
    }

    /** Two ends of the line through (cx, cy) along (vx, vy), far enough apart to cross the whole plane. */
    private static List<double[]> lineAlong(TracedPlane plane, double cx, double cy, double vx, double vy) {
        double reach = (plane.xMax() - plane.xMin()) + (plane.yMax() - plane.yMin());
        return List.of(new double[] {cx - reach * vx, cy - reach * vy}, new double[] {cx + reach * vx, cy + reach * vy});
    }

    /**
     * Put each point in class B when its projection lies past the midpoint of the projected means. Returns the
     * points that land in the wrong class.
     */
    public static List<Integer> misclassified(
            TracedPlane plane, List<Integer> points, List<Integer> labels, double[][] means, double vx, double vy) {
        double threshold = ((means[0][0] + means[1][0]) / 2.0) * vx + ((means[0][1] + means[1][1]) / 2.0) * vy;
        boolean bHigh = (means[1][0] - means[0][0]) * vx + (means[1][1] - means[0][1]) * vy >= 0.0; // which side is B?
        List<Integer> wrong = new ArrayList<>();
        for (int i = 0; i < points.size(); i++) {
            double along = plane.x(points.get(i)) * vx + plane.y(points.get(i)) * vy;
            int guess = (along > threshold) == bHigh ? 1 : 0;
            if (guess != labels.get(i)) {
                wrong.add(points.get(i));
            }
        }
        return wrong;
    }

    /** Move every point to the nearest point of the line through (cx, cy) along v: one number instead of two. */
    public static void project(TracedPlane plane, List<Integer> points, double cx, double cy, double vx, double vy) {
        for (int p : points) {
            double along = (plane.x(p) - cx) * vx + (plane.y(p) - cy) * vy;
            plane.move(p, cx + along * vx, cy + along * vy);
        }
    }

    /** Find the discriminant direction and its decision boundary, compare it with PCA's, and project onto it. */
    public static double[] lda(TracedPlane plane, TracedGrid scatter, Tracer t, List<Integer> points, List<Integer> labels) {
        double[][] means = {classMean(plane, points, labels, 0), classMean(plane, points, labels, 1)};
        for (int k = 0; k < 2; k++) {
            int centre = plane.add(means[k][0], means[k][1], "mean " + NAMES[k], "diamond");
            plane.group(centre, k);
        }
        Scatter s = withinScatter(plane, scatter, points, labels, means);

        double[] w = fisherDirection(s, means[1][0] - means[0][0], means[1][1] - means[0][1]);
        double midX = (means[0][0] + means[1][0]) / 2.0;
        double midY = (means[0][1] + means[1][1]) / 2.0;
        plane.path("LDA direction", lineAlong(plane, midX, midY, w[0], w[1]), false, "path");
        t.set("threshold", midX * w[0] + midY * w[1]);
        // The boundary is the line through the midpoint at right angles to w: one side is A, the other B.
        plane.path("boundary", lineAlong(plane, midX, midY, -w[1], w[0]), false, "done");
        List<Integer> wrong = misclassified(plane, points, labels, means, w[0], w[1]);
        if (!wrong.isEmpty()) {
            plane.markAll(wrong, "rejected");
        }
        t.set("errors along LDA", wrong.size());

        double[] p = principalDirection(plane, points);
        plane.path("PCA direction", lineAlong(plane, midX, midY, p[0], p[1]), false, "visited");
        t.set("errors along PCA", misclassified(plane, points, labels, means, p[0], p[1]).size());

        project(plane, points, midX, midY, w[0], w[1]);
        return w;
    }

    public static void run(Json input, Tracer t) {
        t.legend("path", "LDA direction");
        t.legend("done", "Boundary");
        t.legend("visited", "PCA direction");
        t.legend("rejected", "Misclassified");
        TracedPlane plane = t.plane("data", input.get("plane"));
        List<Integer> points = new ArrayList<>();
        List<Integer> labels = new ArrayList<>();
        for (int k = 0; k < 2; k++) {
            for (Json item : input.get("classes").get(k).asList()) {
                int p = plane.add(item.get(0).asDouble(), item.get(1).asDouble());
                plane.group(p, k);
                points.add(p);
                labels.add(k);
            }
        }
        TracedGrid scatter = t.table("within-class scatter", List.of("x", "y"), List.of("x", "y"));
        lda(plane, scatter, t, points, labels);
    }
}
