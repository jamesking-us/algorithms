// A point-region (bucket) quadtree: squares that split into four when they hold too many points, and a range search that skips squares.
package topics.trees;

import algoviz.Json;
import algoviz.TracedPlane;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class Quadtree {
    /**
     * A square of the plane: x &lt;= px &lt; x + size and y &lt;= py &lt; y + size. A leaf holds up to
     * {@code capacity} points. A square that has split holds none itself: its four children,
     * south-west, south-east, north-west and north-east, cover it exactly.
     */
    public static final class Square {
        final int number;
        final int x;
        final int y;
        final int size;
        final int depth;
        List<Integer> points = new ArrayList<>();
        final List<Square> children = new ArrayList<>();

        Square(int number, int x, int y, int size, int depth) {
            this.number = number;
            this.x = x;
            this.y = y;
            this.size = size;
            this.depth = depth;
        }

        List<double[]> corners() {
            return List.of(new double[] {x, y}, new double[] {x + size, y},
                    new double[] {x + size, y + size}, new double[] {x, y + size});
        }
    }

    private final Tracer t;
    private final TracedPlane plane;
    private final List<Integer> xs;
    private final List<Integer> ys;
    private final int capacity;
    private final List<Square> squares = new ArrayList<>();
    private final Square root;
    private int deepest;
    private int looked;

    public Quadtree(Tracer t, TracedPlane plane, List<Integer> xs, List<Integer> ys, int size, int capacity) {
        this.t = t;
        this.plane = plane;
        this.xs = xs;
        this.ys = ys;
        this.capacity = capacity;
        this.root = newSquare(0, 0, size, 0);
    }

    /** Point names: A, B, ..., Z, then A1, B1, ... */
    public static String name(int i) {
        String letter = String.valueOf((char) ('A' + i % 26));
        return i < 26 ? letter : letter + i / 26;
    }

    private Square newSquare(int x, int y, int size, int depth) {
        Square square = new Square(squares.size(), x, y, size, depth);
        squares.add(square);
        draw(square, null);
        return square;
    }

    private void draw(Square square, String state) {
        plane.path("square " + square.number, square.corners(), true, state);
    }

    /** Which child holds the point: 0 south-west, 1 south-east, 2 north-west, 3 north-east. */
    private int quadrant(Square square, int p) {
        int half = square.size / 2;
        int east = xs.get(p) >= square.x + half ? 1 : 0;
        int north = ys.get(p) >= square.y + half ? 2 : 0;
        return east + north;
    }

    // -- inserting --------------------------------------------------------------------

    /** Walk down to the leaf whose square holds the point; split it while it is full. */
    public void insert(int p) {
        Square square = root;
        while (!square.children.isEmpty()) {
            square = square.children.get(quadrant(square, p));
        }
        draw(square, "active");
        while (square.points.size() == capacity) {
            split(square);
            draw(square, null);
            square = square.children.get(quadrant(square, p));
            draw(square, "active");
        }
        square.points.add(p);
        plane.mark(p, "done");
        draw(square, null);
    }

    /** Give a full square four children and hand its points down to them. */
    private void split(Square square) {
        int half = square.size / 2;
        t.note("The square at (" + square.x + ", " + square.y + ") is full: split it into four of side " + half);
        for (int k = 0; k < 4; k++) {
            int x = square.x + half * (k % 2);
            int y = square.y + half * (k / 2);
            square.children.add(newSquare(x, y, half, square.depth + 1));
        }
        for (int q : square.points) {
            square.children.get(quadrant(square, q)).points.add(q);
        }
        square.points = new ArrayList<>();
        deepest = Math.max(deepest, square.depth + 1);
        t.set("squares", squares.size());
        t.set("depth", deepest);
    }

    // -- range search -----------------------------------------------------------------

    /** Every point inside the rectangle x_lo, y_lo, x_hi, y_hi, edges included. */
    public List<Integer> search(int[] box) {
        List<Integer> found = new ArrayList<>();
        looked = 0;
        search(root, box, found);
        return found;
    }

    private void search(Square square, int[] box, List<Integer> found) {
        int xLo = box[0];
        int yLo = box[1];
        int xHi = box[2];
        int yHi = box[3];
        boolean overlaps = square.x <= xHi && xLo < square.x + square.size
                && square.y <= yHi && yLo < square.y + square.size;
        if (!overlaps) {
            // Nothing in this square can be in the rectangle: skip it and everything under it.
            draw(square, "rejected");
            List<Integer> skipped = new ArrayList<>();
            collect(square, skipped);
            if (!skipped.isEmpty()) {
                plane.markAll(skipped, "rejected");
            }
            return;
        }
        draw(square, "active");
        for (int p : square.points) {
            looked++;
            t.set("points tested", looked);
            if (xLo <= xs.get(p) && xs.get(p) <= xHi && yLo <= ys.get(p) && ys.get(p) <= yHi) {
                found.add(p);
                plane.mark(p, "path");
                t.set("found", found.size());
            } else {
                plane.mark(p, "visited");
            }
        }
        for (Square child : square.children) {
            search(child, box, found);
        }
    }

    /** The points in a square, untraced. */
    private static void collect(Square square, List<Integer> out) {
        out.addAll(square.points);
        for (Square child : square.children) {
            collect(child, out);
        }
    }

    public static void run(Json input, Tracer t) {
        int size = input.get("size").asInt();
        TracedPlane plane = t.plane("plane",
                Json.parse("{\"x_min\": 0, \"x_max\": " + size + ", \"y_min\": 0, \"y_max\": " + size + "}"));
        List<Integer> xs = new ArrayList<>();
        List<Integer> ys = new ArrayList<>();
        for (Json point : input.get("points").asList()) {
            xs.add(point.get(0).asInt());
            ys.add(point.get(1).asInt());
        }
        int capacity = input.get("capacity").asInt();
        t.set("capacity", capacity);
        Quadtree tree = new Quadtree(t, plane, xs, ys, size, capacity);
        List<Integer> points = new ArrayList<>();
        for (int i = 0; i < xs.size(); i++) {
            int p = plane.add(xs.get(i), ys.get(i), name(i), "dot");
            points.add(p);
            tree.insert(p);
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
