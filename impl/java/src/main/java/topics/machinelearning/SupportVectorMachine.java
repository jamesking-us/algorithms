// Support vector machine: the line between two classes with the widest margin, found by sequential minimal optimisation.
package topics.machinelearning;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.TracedPlane;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;

/**
 * A linear support vector machine trained in its dual form.
 *
 * <p>Each point k has a class y_k of +1 or -1 and a multiplier alpha_k between 0 and C, and the
 * multipliers always balance: Σ alpha_k·y_k = 0. The line is w·p + b = 0 with
 * w = Σ alpha_k·y_k·p_k, so only points with alpha above zero, the support vectors, shape it.
 */
public final class SupportVectorMachine {
    private static final double TOLERANCE = 0.001; // stop when no pair of points breaks the optimality conditions by more than this

    /** The maximal violating pair: i and j, and the b that each of them asks for. */
    private record Pair(int i, int j, double high, double low) {}

    private final TracedPlane plane;
    private final TracedGrid alphas;
    private final Tracer t;
    private final List<Integer> points;
    private final List<Integer> signs;
    private final double c;
    private final double[] alpha;
    private final int[] markers; // the diamond over each support vector, or -1
    private double w1 = 0.0;
    private double w2 = 0.0;
    private double b = 0.0;

    public SupportVectorMachine(TracedPlane plane, TracedGrid alphas, Tracer t, List<Integer> points, List<Integer> signs, double c) {
        this.plane = plane;
        this.alphas = alphas;
        this.t = t;
        this.points = points;
        this.signs = signs;
        this.c = c;
        this.alpha = new double[points.size()];
        this.markers = new int[points.size()];
        Arrays.fill(markers, -1);
    }

    /** Two points on the line w1·x + w2·y + b = level, on opposite edges of the plane. None if there is no line. */
    private static List<double[]> line(TracedPlane plane, double w1, double w2, double b, double level) {
        if (w1 == 0.0 && w2 == 0.0) {
            return List.of();
        }
        if (Math.abs(w2) >= Math.abs(w1)) { // closer to horizontal: one end on the left edge, one on the right
            return List.of(
                    new double[] {plane.xMin(), (level - b - w1 * plane.xMin()) / w2},
                    new double[] {plane.xMax(), (level - b - w1 * plane.xMax()) / w2});
        }
        return List.of(
                new double[] {(level - b - w2 * plane.yMin()) / w1, plane.yMin()},
                new double[] {(level - b - w2 * plane.yMax()) / w1, plane.yMax()});
    }

    /** The kernel: here the plain dot product of two points. */
    private double dot(int i, int j) {
        return plane.x(points.get(i)) * plane.x(points.get(j)) + plane.y(points.get(i)) * plane.y(points.get(j));
    }

    /** The b that would put point k exactly on its own margin line: y_k - w·p_k. */
    private double offset(int k) {
        return signs.get(k) - (w1 * plane.x(points.get(k)) + w2 * plane.y(points.get(k)));
    }

    /** w·p + b for point k: positive on the +1 side of the line. */
    private double score(int k) {
        return w1 * plane.x(points.get(k)) + w2 * plane.y(points.get(k)) + b;
    }

    /** Whether alpha_k·y_k may grow: alpha_k is below C for a +1 point, above 0 for a -1 point. */
    private boolean canRaise(int k) {
        return signs.get(k) > 0 ? alpha[k] < c : alpha[k] > 0.0;
    }

    /** Whether alpha_k·y_k may shrink. */
    private boolean canLower(int k) {
        return signs.get(k) > 0 ? alpha[k] > 0.0 : alpha[k] < c;
    }

    /**
     * The maximal violating pair: of the points free to move, i asks for the largest b and j for the smallest.
     *
     * <p>At the optimum no point that may be raised asks for more than any point that may be
     * lowered, and b sits between the two. i or j is -1 if there is none.
     */
    private Pair worstPair() {
        int i = -1;
        int j = -1;
        double high = 0.0;
        double low = 0.0;
        for (int k = 0; k < points.size(); k++) {
            double value = offset(k);
            if (canRaise(k) && (i < 0 || value > high)) {
                i = k;
                high = value;
            }
            if (canLower(k) && (j < 0 || value < low)) {
                j = k;
                low = value;
            }
        }
        return new Pair(i, j, high, low);
    }

    /** Draw the line and the two margin lines, where the score is +1 and -1. */
    private void show() {
        plane.path("boundary", line(plane, w1, w2, b, 0.0), false, "path");
        plane.path("margin +1", line(plane, w1, w2, b, 1.0), false, null);
        plane.path("margin -1", line(plane, w1, w2, b, -1.0), false, null);
    }

    /** Put a diamond over point k while it is a support vector, and take it away when it stops being one. */
    private void markSupport(int k) {
        if (alpha[k] > 0.0 && markers[k] < 0) {
            markers[k] = plane.add(plane.x(points.get(k)), plane.y(points.get(k)), null, "diamond");
            plane.group(markers[k], (signs.get(k) + 1) / 2);
        } else if (alpha[k] == 0.0 && markers[k] >= 0) {
            plane.remove(markers[k]);
            markers[k] = -1;
        }
    }

    /** Move alpha_i and alpha_j together, keeping Σ alpha·y = 0, as far as helps and the limits 0 and C allow. */
    private void step(int i, int j, double high, double low) {
        // Along this direction w changes by d·(p_i - p_j), and the objective is a parabola in d.
        double curvature = dot(i, i) + dot(j, j) - 2.0 * dot(i, j);
        if (curvature <= 0.0) {
            curvature = 1e-12; // two points in the same place: the objective is a straight line, so go to a limit
        }
        double d = (high - low) / curvature;
        double roomI = signs.get(i) > 0 ? c - alpha[i] : alpha[i];
        double roomJ = signs.get(j) > 0 ? alpha[j] : c - alpha[j];
        d = Math.min(d, Math.min(roomI, roomJ));

        alpha[i] = alpha[i] + signs.get(i) * d;
        alpha[j] = alpha[j] - signs.get(j) * d;
        if (d == roomI) {
            alpha[i] = signs.get(i) > 0 ? c : 0.0; // land exactly on the limit
        }
        if (d == roomJ) {
            alpha[j] = signs.get(j) > 0 ? 0.0 : c;
        }
        alphas.setReal(0, i, alpha[i]);
        alphas.setReal(0, j, alpha[j]);
        w1 += d * (plane.x(points.get(i)) - plane.x(points.get(j)));
        w2 += d * (plane.y(points.get(i)) - plane.y(points.get(j)));
    }

    /** Improve the worst pair until no pair breaks the conditions by more than the tolerance. Whether that happened. */
    public boolean train(int maxSteps) {
        for (int steps = 0; steps <= maxSteps; steps++) {
            Pair worst = worstPair();
            if (worst.i() >= 0 && worst.j() >= 0) {
                b = (worst.high() + worst.low()) / 2.0; // b halfway between what the two sides ask for
            }
            if (steps > 0) {
                show();
            }
            if (worst.i() < 0 || worst.j() < 0 || worst.high() - worst.low() < TOLERANCE) {
                return true;
            }
            if (steps == maxSteps) {
                return false;
            }
            t.set("violation", worst.high() - worst.low());
            plane.pair(points.get(worst.i()), points.get(worst.j()));
            step(worst.i(), worst.j(), worst.high(), worst.low());
            markSupport(worst.i());
            markSupport(worst.j());
        }
        return false;
    }

    public int supportVectors() {
        int count = 0;
        for (double a : alpha) {
            if (a > 0.0) {
                count++;
            }
        }
        return count;
    }

    /** Points on the wrong side of the line, or on it. */
    public int trainingErrors() {
        int wrong = 0;
        for (int k = 0; k < points.size(); k++) {
            if (signs.get(k) * score(k) <= 0.0) {
                wrong++;
            }
        }
        return wrong;
    }

    public static void run(Json input, Tracer t) {
        TracedPlane plane = t.plane("data", input.get("plane"));
        List<Integer> points = new ArrayList<>();
        List<Integer> signs = new ArrayList<>();
        List<String> columns = new ArrayList<>();
        for (Json item : input.get("points").asList()) {
            int label = item.get(2).asInt();
            int point = plane.add(item.get(0).asDouble(), item.get(1).asDouble(), Integer.toString(points.size() + 1), "dot");
            plane.group(point, label);
            points.add(point);
            signs.add(label == 1 ? 1 : -1);
            columns.add(Integer.toString(points.size()));
        }
        TracedGrid alphas = t.table("alpha", List.of("alpha"), columns);
        t.set("C", input.get("c"));

        int maxSteps = input.get("max_steps").asInt();
        SupportVectorMachine machine = new SupportVectorMachine(plane, alphas, t, points, signs, input.get("c").asDouble());
        if (!machine.train(maxSteps)) {
            t.note("Stopped at the limit of " + maxSteps + " steps: some pair still breaks the conditions");
        }
        t.set("violation", null);
        t.set("support vectors", machine.supportVectors());
        t.set("training errors", machine.trainingErrors());
    }
}
