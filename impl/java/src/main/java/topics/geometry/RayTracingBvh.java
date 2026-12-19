// Ray tracing with a bounding-volume hierarchy, in two dimensions.
//
// A ray is cast from the eye through each point of a screen, and the question is always the same: which
// shape does it hit first? Testing every shape for every ray is too slow. The hierarchy wraps the shapes
// in boxes, and boxes in bigger boxes: a ray that misses a box cannot hit anything inside it, so one
// cheap test rules out the whole subtree. The shapes here are circles and the boxes are upright
// rectangles.
package topics.geometry;

import algoviz.Fmath;
import algoviz.Json;
import algoviz.TracedNode;
import algoviz.TracedNodes;
import algoviz.TracedPlane;
import algoviz.TracedPlot;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class RayTracingBvh {
    private static final double TAU = 6.283185307179586;
    private static final int SIDES = 16; // a circle is drawn as a polygon of this many sides
    private static final double FAR = 1.0e30; // further than any ray travels

    private RayTracingBvh() {}

    /** The square root by Newton's iteration, written out so that all four languages get the same digits.
     * In your own code, call the library's sqrt. */
    private static double squareRoot(double value) {
        if (value <= 0.0) {
            return 0.0;
        }
        double root = (value + 1.0) / 2.0; // never below the true root
        for (int i = 0; i < 60; i++) {
            root = (root + value / root) / 2.0;
        }
        return root;
    }

    /** How far along the ray from (ox, oy) in direction (dx, dy) it enters the box [x0, y0, x1, y1], in units
     * of the direction's length; -1 if it misses. The slab test: the ray is inside the box while it is between
     * the two vertical sides and between the two horizontal sides at once. */
    private static double entersBox(double[] box, double ox, double oy, double dx, double dy) {
        double near = 0.0;
        double far = FAR;
        for (int axis = 0; axis < 2; axis++) {
            double low = box[axis];
            double high = box[axis + 2];
            double o = axis == 0 ? ox : oy;
            double d = axis == 0 ? dx : dy;
            if (d == 0.0) {
                if (o < low || o > high) {
                    return -1.0;
                }
            } else {
                double first = (low - o) / d;
                double second = (high - o) / d;
                if (first > second) {
                    double swap = first;
                    first = second;
                    second = swap;
                }
                if (first > near) {
                    near = first;
                }
                if (second < far) {
                    far = second;
                }
            }
            if (near > far) {
                return -1.0;
            }
        }
        return near;
    }

    /** How far along the ray it first meets the circle [cx, cy, r]; -1 if it never does. The points of the
     * ray at distance t are on the circle where a quadratic in t is zero. */
    private static double hitsCircle(double[] circle, double ox, double oy, double dx, double dy) {
        double fx = ox - circle[0];
        double fy = oy - circle[1];
        double a = dx * dx + dy * dy;
        double b = 2.0 * (fx * dx + fy * dy);
        double c = fx * fx + fy * fy - circle[2] * circle[2];
        double discriminant = b * b - 4.0 * a * c;
        if (discriminant < 0.0) {
            return -1.0;
        }
        double root = squareRoot(discriminant);
        double t = (-b - root) / (2.0 * a);
        if (t < 0.0) {
            t = (-b + root) / (2.0 * a); // the eye is inside the circle
        }
        return t >= 0.0 ? t : -1.0;
    }

    /** How far along the ray it leaves the picture, for drawing a ray that hits nothing. */
    private static double leavesAt(double[] world, double ox, double oy, double dx, double dy) {
        double far = FAR;
        for (int axis = 0; axis < 2; axis++) {
            double low = world[axis];
            double high = world[axis + 2];
            double o = axis == 0 ? ox : oy;
            double d = axis == 0 ? dx : dy;
            if (d != 0.0) {
                double first = (low - o) / d;
                double second = (high - o) / d;
                if (first > second) {
                    second = first;
                }
                if (second < far) {
                    far = second;
                }
            }
        }
        return far < FAR ? far : 0.0;
    }

    /** A binary tree of boxes over the circles. Every leaf holds one circle. */
    private static final class Hierarchy {
        private final List<double[]> circles;
        private final String split;
        private final TracedPlane plane;
        private final Tracer t;
        private final TracedNodes nodes;
        private final List<double[]> box = new ArrayList<>(); // by node number
        private final List<Integer> leaf = new ArrayList<>(); // the circle in a leaf; -1 for an inner node
        private final TracedNode root;
        private int boxTests = 0;
        private int circleTests = 0;
        private int depth = 0; // boxes on the longest way down
        private int best = -1; // what the last trace found
        private double bestT = -1.0;

        Hierarchy(List<double[]> circles, String split, TracedPlane plane, Tracer t) {
            this.circles = circles;
            this.split = split;
            this.plane = plane;
            this.t = t;
            this.nodes = t.nodes("hierarchy", "tree");
            List<Integer> all = new ArrayList<>();
            for (int i = 0; i < circles.size(); i++) {
                all.add(i);
            }
            this.root = build(all, 1);
        }

        /** The smallest upright box round the given circles. */
        private double[] bounds(List<Integer> members) {
            double[] b = {FAR, FAR, -FAR, -FAR};
            for (int i : members) {
                double[] c = circles.get(i);
                b = new double[] {Math.min(b[0], c[0] - c[2]), Math.min(b[1], c[1] - c[2]), Math.max(b[2], c[0] + c[2]),
                    Math.max(b[3], c[1] + c[2])};
            }
            return b;
        }

        private void drawBox(TracedNode node, String state) {
            double[] b = box.get(node.id());
            plane.path("box " + node.id(), List.of(new double[] {b[0], b[1]}, new double[] {b[2], b[1]},
                    new double[] {b[2], b[3]}, new double[] {b[0], b[3]}), true, state);
        }

        /** Box the given circles, then split them in two along the axis their centres spread furthest on. */
        private TracedNode build(List<Integer> members, int level) {
            if (level > depth) {
                depth = level;
            }
            int count = members.size();
            TracedNode node = count == 1
                    ? nodes.create(members.get(0), "c" + members.get(0))
                    : nodes.create(count, Integer.toString(count));
            box.add(bounds(members));
            leaf.add(count == 1 ? members.get(0) : -1);
            drawBox(node, "frontier");
            if (count > 1) {
                double xLow = FAR;
                double xHigh = -FAR;
                double yLow = FAR;
                double yHigh = -FAR;
                for (int i : members) {
                    xLow = Math.min(xLow, circles.get(i)[0]);
                    xHigh = Math.max(xHigh, circles.get(i)[0]);
                    yLow = Math.min(yLow, circles.get(i)[1]);
                    yHigh = Math.max(yHigh, circles.get(i)[1]);
                }
                final int axis = xHigh - xLow >= yHigh - yLow ? 0 : 1;
                List<Integer> ordered = new ArrayList<>(members);
                ordered.sort((p, q) -> {
                    int byPlace = Double.compare(circles.get(p)[axis], circles.get(q)[axis]);
                    return byPlace != 0 ? byPlace : Integer.compare(p, q);
                });
                int cut = count / 2; // the median: half the circles on each side
                if (split.equals("midpoint")) { // cut space in half instead, whatever that does to the counts
                    double low = circles.get(ordered.get(0))[axis];
                    double high = circles.get(ordered.get(count - 1))[axis];
                    double middle = (low + high) / 2.0;
                    int below = 0;
                    for (int i : ordered) {
                        if (circles.get(i)[axis] < middle) {
                            below++;
                        }
                    }
                    if (below > 0 && below < count) {
                        cut = below;
                    }
                }
                TracedNode left = build(new ArrayList<>(ordered.subList(0, cut)), level + 1);
                TracedNode right = build(new ArrayList<>(ordered.subList(cut, count)), level + 1);
                node.setChildren(List.of(left, right));
            }
            return node;
        }

        /** Finds the first circle the ray hits and how far along, into `best` and `bestT`; -1 and -1 if it
         * hits nothing. With `follow`, every test is shown. */
        void trace(double ox, double oy, double dx, double dy, boolean follow) {
            best = -1;
            bestT = -1.0;
            List<TracedNode> stack = new ArrayList<>();
            stack.add(root);
            List<TracedNode> marked = new ArrayList<>();
            boolean told = false;
            while (!stack.isEmpty()) {
                TracedNode node = stack.remove(stack.size() - 1);
                boxTests++;
                double entry = entersBox(box.get(node.id()), ox, oy, dx, dy);
                boolean skip = entry < 0.0 || (best >= 0 && entry > bestT);
                if (follow) {
                    marked.add(node);
                    nodes.pointer("testing", node);
                    if (skip) {
                        node.mark("target");
                        drawBox(node, "target");
                        if (entry >= 0.0 && !told) {
                            told = true;
                            t.note("The ray enters this box only after its hit on circle " + best
                                    + ": nothing inside can be nearer");
                        }
                    } else {
                        node.mark("visited");
                        drawBox(node, "visited");
                    }
                }
                if (skip) {
                    continue;
                }
                int circle = leaf.get(node.id());
                if (circle >= 0) {
                    circleTests++;
                    double hit = hitsCircle(circles.get(circle), ox, oy, dx, dy);
                    if (hit >= 0.0 && (best < 0 || hit < bestT)) {
                        best = circle;
                        bestT = hit;
                        if (follow) {
                            node.mark("done");
                        }
                    }
                    continue;
                }
                TracedNode left = node.children().get(0);
                TracedNode right = node.children().get(1);
                // Look first in the child whose box centre is nearer along the ray: a hit there may rule the other out.
                if (along(left, ox, oy, dx, dy) <= along(right, ox, oy, dx, dy)) {
                    stack.add(right);
                    stack.add(left);
                } else {
                    stack.add(left);
                    stack.add(right);
                }
            }
            if (follow) {
                nodes.drop("testing");
                t.set("boxes tested for the followed ray", marked.size());
                for (TracedNode node : marked) {
                    node.mark("idle");
                    drawBox(node, "frontier");
                }
            }
        }

        /** How far along the ray's direction the centre of the node's box lies. */
        private double along(TracedNode node, double ox, double oy, double dx, double dy) {
            double[] b = box.get(node.id());
            return ((b[0] + b[2]) / 2.0 - ox) * dx + ((b[1] + b[3]) / 2.0 - oy) * dy;
        }
    }

    public static void run(Json input, Tracer t) {
        t.legend("frontier", "Bounding box");
        t.legend("visited", "Box the ray enters");
        t.legend("target", "Box ruled out: subtree skipped");
        t.legend("done", "Circle hit");
        t.legend("path", "Ray");
        List<double[]> circles = new ArrayList<>();
        for (Json circle : input.get("circles").asList()) {
            circles.add(new double[] {circle.get(0).asDouble(), circle.get(1).asDouble(), circle.get(2).asDouble()});
        }
        TracedPlane plane = t.plane("scene", input.get("plane"));
        for (int i = 0; i < circles.size(); i++) {
            double[] c = circles.get(i);
            List<double[]> outline = new ArrayList<>();
            for (int k = 0; k < SIDES; k++) {
                outline.add(new double[] {c[0] + c[2] * Fmath.cos(TAU * k / SIDES), c[1] + c[2] * Fmath.sin(TAU * k / SIDES)});
            }
            plane.path("circle " + i, outline, true, null);
        }
        double ox = input.get("eye").get(0).asDouble();
        double oy = input.get("eye").get(1).asDouble();
        plane.add(ox, oy, "eye", "diamond");
        Json screen = input.get("screen");
        double sx0 = screen.get(0).get(0).asDouble();
        double sy0 = screen.get(0).get(1).asDouble();
        double sx1 = screen.get(1).get(0).asDouble();
        double sy1 = screen.get(1).get(1).asDouble();
        plane.path("screen", List.of(new double[] {sx0, sy0}, new double[] {sx1, sy1}), false, null);
        Hierarchy hierarchy = new Hierarchy(circles, input.get("split").asString(), plane, t);
        t.set("depth of the tree", hierarchy.depth);
        int rays = input.get("rays").asInt();
        Json frame = input.get("plane");
        double[] world = {frame.get("x_min").asDouble(), frame.get("y_min").asDouble(), frame.get("x_max").asDouble(),
            frame.get("y_max").asDouble()};
        TracedPlot chart = t.plot("tests", List.of("with the hierarchy", "one by one"), "ray", "tests");
        int followed = input.get("follow").asInt();
        if (followed >= 0) {
            double dx = sx0 + (sx1 - sx0) * followed / (rays - 1) - ox;
            double dy = sy0 + (sy1 - sy0) * followed / (rays - 1) - oy;
            t.note("Follow ray " + followed + " down the tree: test a box, and go inside only if the ray enters it");
            double reach = leavesAt(world, ox, oy, dx, dy);
            plane.path("ray " + followed, List.of(new double[] {ox, oy}, new double[] {ox + dx * reach, oy + dy * reach}),
                    false, "path");
            hierarchy.trace(ox, oy, dx, dy, true);
            hierarchy.boxTests = 0; // this ray is traced again in its turn
            hierarchy.circleTests = 0;
        }
        for (int ray = 0; ray < rays; ray++) { // one ray through each point of the screen
            double dx = sx0 + (sx1 - sx0) * ray / (rays - 1) - ox;
            double dy = sy0 + (sy1 - sy0) * ray / (rays - 1) - oy;
            int before = hierarchy.boxTests + hierarchy.circleTests;
            hierarchy.trace(ox, oy, dx, dy, false);
            double reach = hierarchy.best >= 0 ? hierarchy.bestT : leavesAt(world, ox, oy, dx, dy);
            plane.path("ray " + ray, List.of(new double[] {ox, oy}, new double[] {ox + dx * reach, oy + dy * reach}),
                    false, "path");
            if (hierarchy.best >= 0) {
                plane.add(ox + dx * reach, oy + dy * reach);
            }
            chart.add("with the hierarchy", ray, hierarchy.boxTests + hierarchy.circleTests - before);
            chart.add("one by one", ray, circles.size());
            t.set("box tests", hierarchy.boxTests);
            t.set("circle tests", hierarchy.circleTests);
            t.set("one by one would test", (ray + 1) * circles.size());
        }
    }
}
