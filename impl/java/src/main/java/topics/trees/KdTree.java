// A k-d tree in two dimensions: split at the median on x, then on y, and search by pruning whole cells.
package topics.trees;

import algoviz.Fmath;
import algoviz.Json;
import algoviz.TracedNode;
import algoviz.TracedNodes;
import algoviz.TracedPlane;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Comparator;
import java.util.List;

/**
 * Points in a 2-d tree. A node at even depth splits its cell with a vertical line through its point
 * and compares x; a node at odd depth splits with a horizontal line and compares y. Points on the
 * low side of the line (equal coordinates included) are in the left subtree, points on the high
 * side in the right subtree.
 */
public final class KdTree {
    private static final int X = 0;
    private static final int STEPS = 36; // corners of the polygon drawn for a circle
    private static final double TURN = 6.283185307179586 / STEPS;

    private final Tracer t;
    private final TracedPlane plane;
    private final List<Integer> xs;
    private final List<Integer> ys;
    private final TracedNodes nodes;
    private TracedNode root;
    private final List<Integer> point = new ArrayList<>(); // the point each node holds, by node number
    private final List<Integer> axisOf = new ArrayList<>(); // the coordinate each node compares
    private final List<List<double[]>> lineOf = new ArrayList<>(); // each node's splitting line, for drawing
    private int measured;
    private int pruned;
    private int best = -1;
    private int bestD2;

    public KdTree(Tracer t, TracedPlane plane, List<Integer> xs, List<Integer> ys) {
        this.t = t;
        this.plane = plane;
        this.xs = xs;
        this.ys = ys;
        this.nodes = t.nodes("tree", "tree");
    }

    /** Point names: A, B, ..., Z, then A1, B1, ... */
    public static String name(int i) {
        String letter = String.valueOf((char) ('A' + i % 26));
        return i < 26 ? letter : letter + i / 26;
    }

    /** A circle around (cx, cy) through (px, py), as a polygon: no square root is needed. */
    public static List<double[]> circle(double cx, double cy, double px, double py) {
        double dx = px - cx;
        double dy = py - cy;
        List<double[]> corners = new ArrayList<>();
        for (int k = 0; k < STEPS; k++) {
            double c = Fmath.cos(k * TURN);
            double s = Fmath.sin(k * TURN);
            corners.add(new double[] {cx + (dx * c - dy * s), cy + (dx * s + dy * c)});
        }
        return corners;
    }

    public int coord(int p, int axis) {
        return axis == X ? xs.get(p) : ys.get(p);
    }

    // -- building ---------------------------------------------------------------------

    /** Build the tree over the points. {@code box} is the plane: x_lo, y_lo, x_hi, y_hi. */
    public void build(List<Integer> points, int[] box) {
        root = build(points, 0, box, null, "");
        nodes.pointer("root", root);
    }

    /** Make the subtree for the points in one cell and hang it from {@code parent} on {@code side}. */
    private TracedNode build(List<Integer> points, int depth, int[] box, TracedNode parent, String side) {
        if (points.isEmpty()) {
            return null;
        }
        int axis = depth % 2;
        plane.markAll(points, "frontier");
        // The median in this coordinate; ties are broken by the other coordinate, then by number.
        List<Integer> ordered = new ArrayList<>(points);
        ordered.sort(Comparator.<Integer>comparingInt(p -> coord(p, axis))
                .thenComparingInt(p -> coord(p, 1 - axis))
                .thenComparingInt(p -> p));
        int middle = ordered.size() / 2;
        int p = ordered.get(middle);
        plane.mark(p, "pivot");
        int xLo = box[0];
        int yLo = box[1];
        int xHi = box[2];
        int yHi = box[3];
        List<double[]> line;
        int[] lowBox;
        int[] highBox;
        if (axis == X) {
            line = List.of(new double[] {xs.get(p), yLo}, new double[] {xs.get(p), yHi});
            lowBox = new int[] {xLo, yLo, xs.get(p), yHi};
            highBox = new int[] {xs.get(p), yLo, xHi, yHi};
        } else {
            line = List.of(new double[] {xLo, ys.get(p)}, new double[] {xHi, ys.get(p)});
            lowBox = new int[] {xLo, yLo, xHi, ys.get(p)};
            highBox = new int[] {xLo, ys.get(p), xHi, yHi};
        }
        plane.path("split " + name(p), line, false, null);

        TracedNode node = nodes.create(p, name(p));
        node.note(axis == X ? "x" : "y");
        point.add(p);
        axisOf.add(axis);
        lineOf.add(line);
        if (parent != null) {
            parent.setChild(side, node);
        }
        plane.mark(p, "done");

        build(ordered.subList(0, middle), depth + 1, lowBox, node, "left");
        build(ordered.subList(middle + 1, ordered.size()), depth + 1, highBox, node, "right");
        return node;
    }

    // -- nearest neighbour ------------------------------------------------------------

    private int distance2(int p, int qx, int qy) {
        int dx = xs.get(p) - qx;
        int dy = ys.get(p) - qy;
        return dx * dx + dy * dy;
    }

    /** The point nearest to (qx, qy), which is point {@code q} of the plane. Squared distances only. */
    public int nearest(int q, int qx, int qy) {
        best = -1;
        bestD2 = 0;
        nearest(root, q, qx, qy);
        nodes.drop("cur");
        return best;
    }

    private void nearest(TracedNode node, int q, int qx, int qy) {
        if (node == null) {
            return;
        }
        int p = point.get(node.id());
        int axis = axisOf.get(node.id());
        nodes.pointer("cur", node);
        plane.pair(q, p);
        int d2 = distance2(p, qx, qy);
        measured++;
        t.set("measured", measured);
        if (best < 0 || d2 < bestD2) {
            if (best >= 0) {
                plane.mark(best, "visited");
            }
            best = p;
            bestD2 = d2;
            plane.mark(p, "path");
            plane.path("best", List.of(new double[] {qx, qy}, new double[] {xs.get(p), ys.get(p)}), false, "path");
            plane.path("reach", circle(qx, qy, xs.get(p), ys.get(p)), true, "frontier");
            t.set("best", name(p));
            t.set("best d²", d2);
        } else {
            plane.mark(p, "visited");
        }
        node.mark("visited");

        // Search the side of the line the query is on first: the best is most likely there.
        int gap = (axis == X ? qx : qy) - coord(p, axis);
        TracedNode nearer = gap < 0 ? node.left() : node.right();
        TracedNode farther = gap < 0 ? node.right() : node.left();
        nearest(nearer, q, qx, qy);
        if (farther == null) {
            return;
        }
        // The far side can only hold a nearer point if the line is nearer than the best so far.
        nodes.pointer("cur", node);
        plane.path("split " + name(p), lineOf.get(node.id()), false, "active");
        int distance = Math.abs(gap);
        if (gap * gap < bestD2) {
            t.note("The line through " + name(p) + " is " + distance + " away: " + distance + "² = " + gap * gap
                    + " < " + bestD2 + ", the best d², so a nearer point may lie beyond it");
            plane.path("split " + name(p), lineOf.get(node.id()), false, null);
            nearest(farther, q, qx, qy);
        } else {
            t.note("The line through " + name(p) + " is " + distance + " away: " + distance + "² = " + gap * gap
                    + " ≥ " + bestD2 + ", the best d², so skip everything beyond it");
            plane.path("split " + name(p), lineOf.get(node.id()), false, null);
            prune(farther);
        }
    }

    // -- range search -----------------------------------------------------------------

    /** Every point inside the rectangle x_lo, y_lo, x_hi, y_hi, edges included. */
    public List<Integer> search(int[] box) {
        List<Integer> found = new ArrayList<>();
        search(root, box, found);
        nodes.drop("cur");
        return found;
    }

    private void search(TracedNode node, int[] box, List<Integer> found) {
        if (node == null) {
            return;
        }
        int p = point.get(node.id());
        int axis = axisOf.get(node.id());
        int xLo = box[0];
        int yLo = box[1];
        int xHi = box[2];
        int yHi = box[3];
        nodes.pointer("cur", node);
        plane.probe(p);
        measured++;
        t.set("measured", measured);
        if (xLo <= xs.get(p) && xs.get(p) <= xHi && yLo <= ys.get(p) && ys.get(p) <= yHi) {
            found.add(p);
            plane.mark(p, "path");
            node.mark("path");
            t.set("found", found.size());
        } else {
            plane.mark(p, "visited");
            node.mark("visited");
        }
        // The left subtree is on the low side of the line, the right subtree on the high side.
        int c = coord(p, axis);
        int lo = axis == X ? xLo : yLo;
        int hi = axis == X ? xHi : yHi;
        if (lo <= c) {
            search(node.left(), box, found);
        } else {
            prune(node.left());
        }
        if (c <= hi) {
            search(node.right(), box, found);
        } else {
            prune(node.right());
        }
    }

    // -- shared -----------------------------------------------------------------------

    /** Skip a whole subtree: none of its points is looked at. */
    private void prune(TracedNode node) {
        if (node == null) {
            return;
        }
        List<Integer> skipped = new ArrayList<>();
        collect(node, skipped);
        nodes.pointer("cur", node);
        node.mark("rejected");
        plane.markAll(skipped, "rejected");
        pruned += skipped.size();
        t.set("skipped", pruned);
    }

    /** The points of a subtree, untraced. */
    private void collect(TracedNode node, List<Integer> out) {
        if (node == null) {
            return;
        }
        out.add(point.get(node.id()));
        collect(node.left(), out);
        collect(node.right(), out);
    }

    public static void run(Json input, Tracer t) {
        Json spec = input.get("plane");
        TracedPlane plane = t.plane("plane", spec);
        List<Integer> xs = new ArrayList<>();
        List<Integer> ys = new ArrayList<>();
        for (Json point : input.get("points").asList()) {
            xs.add(point.get(0).asInt());
            ys.add(point.get(1).asInt());
        }
        List<Integer> points = new ArrayList<>();
        for (int i = 0; i < xs.size(); i++) {
            points.add(plane.add(xs.get(i), ys.get(i), name(i), "dot"));
        }
        KdTree tree = new KdTree(t, plane, xs, ys);
        tree.build(points, new int[] {spec.get("x_min").asInt(), spec.get("y_min").asInt(),
            spec.get("x_max").asInt(), spec.get("y_max").asInt()});
        t.set("points", points.size());

        if (input.has("nearest")) {
            int qx = input.get("nearest").get(0).asInt();
            int qy = input.get("nearest").get(1).asInt();
            plane.markAll(points, "idle");
            int q = plane.add(qx, qy, "q", "diamond");
            plane.mark(q, "target");
            tree.nearest(q, qx, qy);
        }
        if (input.has("range")) {
            Json range = input.get("range");
            int[] box = {range.get(0).asInt(), range.get(1).asInt(), range.get(2).asInt(), range.get(3).asInt()};
            plane.markAll(points, "idle");
            plane.path("range", List.of(new double[] {box[0], box[1]}, new double[] {box[2], box[1]},
                    new double[] {box[2], box[3]}, new double[] {box[0], box[3]}), true, "target");
            tree.search(box);
        }
    }
}
