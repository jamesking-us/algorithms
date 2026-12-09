// Barnes-Hut: a quadtree that knows the mass and centre of mass of every square, and a force computation that
// treats a far-away square as one body.
package topics.simulation;

import algoviz.Json;
import algoviz.TracedPlane;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class BarnesHut {
    /**
     * A square of the plane, x &lt;= px &lt; x + size and y &lt;= py &lt; y + size, with the total mass of the
     * bodies in it and their mass-weighted coordinate sums (whole numbers, so the tree is exact). A leaf holds at
     * most one body; a square that has split holds none itself, and its four children cover it.
     */
    private static final class Square {
        final int number;
        final int x;
        final int y;
        final int size;
        int body = -1;
        long mass;
        long massX;
        long massY;
        final List<Square> children = new ArrayList<>();

        Square(int number, int x, int y, int size) {
            this.number = number;
            this.x = x;
            this.y = y;
            this.size = size;
        }

        List<double[]> corners() {
            return List.of(new double[] {x, y}, new double[] {x + size, y}, new double[] {x + size, y + size},
                    new double[] {x, y + size});
        }

        boolean holds(int px, int py) {
            return x <= px && px < x + size && y <= py && py < y + size;
        }
    }

    private final Tracer t;
    private final TracedPlane plane;
    private final List<Integer> xs;
    private final List<Integer> ys;
    private final List<Integer> masses;
    private final List<Square> squares = new ArrayList<>();
    private final Square root;
    private int target;
    private double theta;
    private double arrow;
    private double ax;
    private double ay;
    private int interactions;

    private BarnesHut(Tracer t, TracedPlane plane, List<Integer> xs, List<Integer> ys, List<Integer> masses,
            int size) {
        this.t = t;
        this.plane = plane;
        this.xs = xs;
        this.ys = ys;
        this.masses = masses;
        this.root = newSquare(0, 0, size);
    }

    /** Body names: A, B, ..., Z, then A1, B1, ... */
    static String name(int i) {
        String letter = String.valueOf((char) ('A' + i % 26));
        return i < 26 ? letter : letter + (i / 26);
    }

    private Square newSquare(int x, int y, int size) {
        Square square = new Square(squares.size(), x, y, size);
        squares.add(square);
        draw("square", square, "rejected");
        return square;
    }

    /** Outline a square. The walk outlines the squares it opens or groups afresh, on top of the tree. */
    private void draw(String kind, Square square, String state) {
        plane.path(kind + " " + square.number, square.corners(), true, state);
    }

    /** Which child holds the body: 0 south-west, 1 south-east, 2 north-west, 3 north-east. */
    private int quadrant(Square square, int b) {
        int half = square.size / 2;
        int east = xs.get(b) >= square.x + half ? 1 : 0;
        int north = ys.get(b) >= square.y + half ? 2 : 0;
        return east + north;
    }

    private void addMass(Square square, int b) {
        square.mass += masses.get(b);
        square.massX += (long) masses.get(b) * xs.get(b);
        square.massY += (long) masses.get(b) * ys.get(b);
    }

    // -- building ------------------------------------------------------------------

    /**
     * Walk down from the root, adding the body's mass to every square on the way, to an empty leaf. A leaf that
     * already holds a body splits, and both carry on down until they are apart.
     */
    private void insert(int b) {
        Square square = root;
        while (true) {
            addMass(square, b);
            if (!square.children.isEmpty()) {
                square = square.children.get(quadrant(square, b));
            } else if (square.body == -1) {
                square.body = b;
                return;
            } else {
                split(square);
                square = square.children.get(quadrant(square, b));
            }
        }
    }

    private void split(Square square) {
        int half = square.size / 2;
        for (int k = 0; k < 4; k++) {
            square.children.add(newSquare(square.x + half * (k % 2), square.y + half * (k / 2), half));
        }
        int old = square.body;
        square.body = -1;
        Square child = square.children.get(quadrant(square, old));
        child.body = old;
        addMass(child, old);
        t.set("squares", squares.size());
    }

    // -- the force on one body -----------------------------------------------------

    /**
     * The pull on the target: m * (dx, dy) / r^2 from every body, the two-dimensional law of gravity, with a
     * far-away square standing in for all its bodies at their centre of mass.
     */
    private double[] force(int target, double theta, double arrow) {
        this.target = target;
        this.theta = theta;
        this.arrow = arrow;
        ax = 0.0;
        ay = 0.0;
        interactions = 0;
        visit(root);
        return new double[] {ax, ay};
    }

    private void visit(Square square) {
        if (square.mass == 0 || square.body == target) {
            return; // an empty square pulls nothing, and the target does not pull itself
        }
        int tx = xs.get(target);
        int ty = ys.get(target);
        if (square.body >= 0) {
            int b = square.body;
            pull(masses.get(b), xs.get(b) - tx, ys.get(b) - ty);
            plane.mark(b, "visited");
            tracePull();
            return;
        }
        double cx = (double) square.massX / square.mass;
        double cy = (double) square.massY / square.mass;
        double dx = cx - tx;
        double dy = cy - ty;
        double d2 = dx * dx + dy * dy;
        double side = square.size;
        // Far enough when side / distance < theta; squared, so no square root is needed. A square that holds the
        // target is always opened: its centre of mass includes the target itself.
        if (!square.holds(tx, ty) && side * side < theta * theta * d2) {
            pull(square.mass, dx, dy);
            draw("group", square, "done");
            List<Integer> inside = new ArrayList<>();
            collect(square, inside);
            plane.markAll(inside, "tree");
            int centre = plane.add(cx, cy, null, "diamond");
            plane.mark(centre, "done");
            tracePull();
            return;
        }
        draw("opened", square, "frontier");
        for (Square child : square.children) {
            visit(child);
        }
    }

    private void pull(long mass, double dx, double dy) {
        double d2 = dx * dx + dy * dy;
        ax += mass * dx / d2;
        ay += mass * dy / d2;
        interactions++;
    }

    private void tracePull() {
        double tx = xs.get(target);
        double ty = ys.get(target);
        plane.path("force", List.of(new double[] {tx, ty}, new double[] {tx + arrow * ax, ty + arrow * ay}), false,
                "path");
        t.set("interactions", interactions);
    }

    /** The bodies in a square, untraced, in tree order. */
    private static void collect(Square square, List<Integer> out) {
        if (square.body >= 0) {
            out.add(square.body);
        }
        for (Square child : square.children) {
            collect(child, out);
        }
    }

    public static void run(Json input, Tracer t) {
        int size = input.get("size").asInt();
        TracedPlane plane = t.plane("plane",
                Json.parse("{\"x_min\": 0, \"x_max\": " + size + ", \"y_min\": 0, \"y_max\": " + size + "}"));
        t.legend("active", "Target");
        t.legend("visited", "Pulls directly");
        t.legend("tree", "Pulls as a group");
        t.legend("frontier", "Opened");
        t.legend("done", "Centre of mass");
        List<Integer> xs = new ArrayList<>();
        List<Integer> ys = new ArrayList<>();
        List<Integer> masses = new ArrayList<>();
        for (Json body : input.get("bodies").asList()) {
            xs.add(body.get(0).asInt());
            ys.add(body.get(1).asInt());
            masses.add(body.get(2).asInt());
        }
        int n = xs.size();
        int target = input.get("target").asInt();
        double theta = input.get("theta").asDouble();
        t.set("theta", theta);
        BarnesHut tree = new BarnesHut(t, plane, xs, ys, masses, size);
        for (int b = 0; b < n; b++) {
            // past 26 bodies the labels would crowd the picture
            plane.add(xs.get(b), ys.get(b), n <= 26 ? name(b) + " (" + masses.get(b) + ")" : null, "dot");
            tree.insert(b);
        }
        plane.mark(target, "active");
        t.set("direct sum", n - 1);
        double arrow = input.get("arrow").asDouble();
        double ex = 0.0;
        double ey = 0.0;
        for (int b = 0; b < n; b++) { // the exact sum over every other body, for comparison
            if (b == target) {
                continue;
            }
            double dx = xs.get(b) - xs.get(target);
            double dy = ys.get(b) - ys.get(target);
            double d2 = dx * dx + dy * dy;
            ex += masses.get(b) * dx / d2;
            ey += masses.get(b) * dy / d2;
        }
        double tx = xs.get(target);
        double ty = ys.get(target);
        plane.path("exact", List.of(new double[] {tx, ty}, new double[] {tx + arrow * ex, ty + arrow * ey}), false,
                "pivot");
        t.set("exact x", ex);
        t.set("exact y", ey);
        t.set("interactions", 0);
        double[] force = tree.force(target, theta, arrow);
        t.set("force x", force[0]);
        t.set("force y", force[1]);
    }
}
