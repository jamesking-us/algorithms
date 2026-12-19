// RRT motion planning: grow a tree from the start through free space by repeatedly picking a random
// point, finding the tree node nearest to it and taking one short step from that node towards the point.
// A step that would cross an obstacle is thrown away. When a node lands near the goal, the route is read
// back through the parents.
package topics.gamesearch;

import algoviz.Json;
import algoviz.Prng;
import algoviz.TracedPlane;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Collections;
import java.util.List;

/** The tree being grown: every node is a point with a parent, and the start is node 0. */
public final class RrtMotionPlanning {
    private final TracedPlane plane;
    private final double[][] obstacles; // each x_min, y_min, x_max, y_max
    private final double[] goal;
    private final double step;
    private final double goalRadius;
    private final double goalBias;
    private final Prng prng;
    private final Tracer t;
    final List<Double> x = new ArrayList<>();
    final List<Double> y = new ArrayList<>();
    final List<Integer> parent = new ArrayList<>();
    final List<Integer> point = new ArrayList<>(); // the plane's number for each node
    int samples;
    int blocked;
    private final int goalPoint;
    private int probe = -1; // the plane's number for the sample being shown, once there is one
    private final double[] interval = new double[2]; // the part of a segment still inside, while it is being clipped

    RrtMotionPlanning(TracedPlane plane, double[][] obstacles, double[] start, double[] goal, double step,
            double goalRadius, double goalBias, Prng prng, Tracer t) {
        this.plane = plane;
        this.obstacles = obstacles;
        this.goal = goal;
        this.step = step;
        this.goalRadius = goalRadius;
        this.goalBias = goalBias;
        this.prng = prng;
        this.t = t;
        x.add(start[0]);
        y.add(start[1]);
        parent.add(-1);
        for (int k = 0; k < obstacles.length; k++) {
            double[] box = obstacles[k];
            plane.path("obstacle " + (k + 1), List.of(new double[] {box[0], box[1]}, new double[] {box[2], box[1]},
                    new double[] {box[2], box[3]}, new double[] {box[0], box[3]}), true, "visited");
        }
        point.add(plane.add(start[0], start[1], "start", "dot"));
        plane.mark(point.get(0), "pivot");
        goalPoint = plane.add(goal[0], goal[1], "goal", "dot");
        plane.mark(goalPoint, "target");
    }

    /**
     * Newton's method, written out so that every language computes the same digits: start above the
     * root and step down until the steps stop getting smaller.
     */
    static double squareRoot(double x) {
        if (x <= 0.0) {
            return 0.0;
        }
        double root = x > 1.0 ? x : 1.0;
        while (true) {
            double closer = 0.5 * (root + x / root);
            if (closer >= root) {
                return root;
            }
            root = closer;
        }
    }

    /**
     * One pair of opposite sides: narrow the interval of s for which a + s (b - a) lies between them.
     * False if the interval becomes empty.
     */
    private static boolean clip(double start, double delta, double low, double high, double[] interval) {
        if (delta == 0.0) {
            return !(start < low || start > high); // parallel to these sides: inside them or outside
        }
        double first = (low - start) / delta;
        double second = (high - start) / delta;
        if (first > second) {
            double swapped = first;
            first = second;
            second = swapped;
        }
        if (first > interval[0]) {
            interval[0] = first;
        }
        if (second < interval[1]) {
            interval[1] = second;
        }
        return interval[0] <= interval[1];
    }

    /**
     * Whether the segment from a to b touches a rectangle. The segment is a + s (b - a) for s from 0 to 1;
     * each pair of opposite sides admits an interval of s, and the segment touches the rectangle exactly
     * when the two intervals and [0, 1] have a point in common.
     */
    private boolean crosses(double ax, double ay, double bx, double by, double[] box) {
        interval[0] = 0.0;
        interval[1] = 1.0;
        if (!clip(ax, bx - ax, box[0], box[2], interval)) {
            return false;
        }
        return clip(ay, by - ay, box[1], box[3], interval);
    }

    /** A length rounded to one decimal place, for showing. */
    private static double onePlace(double value) {
        return (int) (value * 10.0 + 0.5) / 10.0;
    }

    /** A random point of the plane, or, with probability goalBias, the goal itself. */
    private double[] sample() {
        boolean towardsGoal = prng.nextDouble() < goalBias;
        if (towardsGoal) {
            return new double[] {goal[0], goal[1]};
        }
        double u = prng.nextDouble();
        double v = prng.nextDouble();
        return new double[] {plane.xMin() + u * (plane.xMax() - plane.xMin()), plane.yMin() + v * (plane.yMax() - plane.yMin())};
    }

    /** The node closest to a point, by comparing squared distances; the earliest of equals. */
    private int nearest(double px, double py) {
        int best = 0;
        double bestDistance = (x.get(0) - px) * (x.get(0) - px) + (y.get(0) - py) * (y.get(0) - py);
        for (int node = 1; node < x.size(); node++) {
            double distance = (x.get(node) - px) * (x.get(node) - px) + (y.get(node) - py) * (y.get(node) - py);
            if (distance < bestDistance) {
                best = node;
                bestDistance = distance;
            }
        }
        return best;
    }

    /** Whether the straight segment from a to b stays clear of every obstacle. */
    private boolean free(double ax, double ay, double bx, double by) {
        for (double[] box : obstacles) {
            if (crosses(ax, ay, bx, by, box)) {
                return false;
            }
        }
        return true;
    }

    /**
     * One round: sample, find the nearest node, step towards the sample. Returns the new node, or
     * -1 if the step was blocked.
     */
    private int extend(boolean detailed) {
        samples++;
        double[] sampled = sample();
        double sx = sampled[0];
        double sy = sampled[1];
        int near = nearest(sx, sy);
        if (detailed) {
            if (probe == -1) {
                probe = plane.add(sx, sy, "sample", "diamond");
                plane.mark(probe, "active");
            } else {
                plane.move(probe, sx, sy);
            }
            plane.pair(probe, point.get(near));
        }
        double fromX = x.get(near);
        double fromY = y.get(near);
        double dx = sx - fromX;
        double dy = sy - fromY;
        double squared = dx * dx + dy * dy;
        if (squared == 0.0) {
            return -1; // the sample is a node already
        }
        double nx = sx;
        double ny = sy;
        if (squared > step * step) {
            double scale = step / squareRoot(squared);
            nx = fromX + dx * scale;
            ny = fromY + dy * scale;
        }
        if (!free(fromX, fromY, nx, ny)) {
            blocked++;
            if (detailed) {
                plane.path("blocked", List.of(new double[] {fromX, fromY}, new double[] {nx, ny}), false, "frontier");
            }
            return -1;
        }
        x.add(nx);
        y.add(ny);
        parent.add(near);
        point.add(plane.add(nx, ny));
        int node = x.size() - 1;
        plane.path("edge " + node, List.of(new double[] {fromX, fromY}, new double[] {nx, ny}), false, "tree");
        return node;
    }

    private boolean reached(int node) {
        double dx = x.get(node) - goal[0];
        double dy = y.get(node) - goal[1];
        return dx * dx + dy * dy <= goalRadius * goalRadius;
    }

    /**
     * Extend the tree until a node is within reach of the goal. Returns that node, or -1 if the
     * samples run out. The first `detail` rounds show the sample and the nearest node.
     */
    int grow(int maxSamples, int detail) {
        for (int round = 0; round < maxSamples; round++) {
            boolean detailed = samples < detail;
            int node = extend(detailed);
            if (detailed) {
                t.set("samples", samples);
            }
            if (node != -1 && reached(node)) {
                return node;
            }
            if (detailed && samples == detail) {
                hideSample();
                t.note("Every round is the same. From here on only the nodes that are added are shown");
            }
        }
        return -1;
    }

    /** Take the sample and the last blocked step off the picture. */
    void hideSample() {
        if (probe != -1) {
            plane.remove(probe);
            probe = -1;
            if (blocked > 0) {
                plane.path("blocked", List.of(), false, null);
            }
        }
    }

    /** The nodes from the start to a node, read back through the parents. */
    List<Integer> route(int node) {
        List<Integer> nodes = new ArrayList<>();
        while (node != -1) {
            nodes.add(node);
            node = parent.get(node);
        }
        Collections.reverse(nodes);
        return nodes;
    }

    private static double[] reals(Json list) {
        List<Json> items = list.asList();
        double[] values = new double[items.size()];
        for (int k = 0; k < values.length; k++) {
            values[k] = items.get(k).asDouble();
        }
        return values;
    }

    /** Grow a tree for the input's map and return the route found (empty if there is none). */
    public static List<Integer> plan(Json input, Tracer t) {
        t.legend("visited", "Obstacle");
        t.legend("tree", "Tree");
        t.legend("pivot", "Start");
        t.legend("target", "Goal");
        t.legend("active", "Sample");
        t.legend("frontier", "Blocked step");
        t.legend("path", "Route");
        TracedPlane plane = t.plane("space", input.get("plane"));
        List<Json> boxes = input.get("obstacles").asList();
        double[][] obstacles = new double[boxes.size()][];
        for (int k = 0; k < obstacles.length; k++) {
            obstacles[k] = reals(boxes.get(k));
        }
        RrtMotionPlanning tree = new RrtMotionPlanning(plane, obstacles, reals(input.get("start")),
                reals(input.get("goal")), input.get("step").asDouble(), input.get("goal_radius").asDouble(),
                input.get("goal_bias").asDouble(), new Prng(input.get("seed").asLong()), t);
        int last = tree.grow(input.get("max_samples").asInt(), input.get("detail").asInt());
        tree.hideSample();
        t.set("samples", tree.samples);
        t.set("nodes", tree.x.size());
        t.set("blocked steps", tree.blocked);
        if (last == -1) {
            t.note("No node came within reach of the goal in " + tree.samples
                    + " samples: that is no proof that there is no route");
            return List.of();
        }
        List<Integer> nodes = tree.route(last);
        double length = 0.0;
        List<double[]> line = new ArrayList<>();
        List<Integer> points = new ArrayList<>();
        for (int k = 0; k < nodes.size(); k++) {
            int node = nodes.get(k);
            line.add(new double[] {tree.x.get(node), tree.y.get(node)});
            if (k > 0) {
                int before = nodes.get(k - 1);
                double dx = tree.x.get(node) - tree.x.get(before);
                double dy = tree.y.get(node) - tree.y.get(before);
                length += squareRoot(dx * dx + dy * dy);
                points.add(tree.point.get(node));
            }
        }
        plane.path("route", line, false, "path");
        plane.markAll(points, "path");
        t.set("route length", onePlace(length));
        t.note("A node is within reach of the goal after " + tree.samples
                + " samples. Its parents lead back to the start: a route of " + (nodes.size() - 1) + " steps");
        return nodes;
    }

    public static void run(Json input, Tracer t) {
        plan(input, t);
    }
}
