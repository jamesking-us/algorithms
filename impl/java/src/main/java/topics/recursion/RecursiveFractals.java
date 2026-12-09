// Recursive fractals: shapes drawn by replacing each piece with smaller copies of the whole, down to a set depth.
//
// The Koch curve replaces a segment with four segments a third as long, the middle two bent out at
// 60 degrees. The Sierpinski triangle replaces a triangle with the three corner triangles of half the
// size. The H-tree draws an H and then a half-size H on each of its four tips.
package topics.recursion;

import algoviz.Fmath;
import algoviz.Json;
import algoviz.TracedPlane;
import algoviz.Tracer;
import java.util.List;

/** Draws one fractal on a plane; t.enter shows the depth of each call. */
public final class RecursiveFractals {
    /** 60 degrees. */
    private static final double THIRD_TURN = Fmath.PI / 3;

    private final TracedPlane plane;
    private final Tracer t;
    private int pieces; // the smallest pieces drawn so far

    private RecursiveFractals(TracedPlane plane, Tracer t) {
        this.plane = plane;
        this.t = t;
    }

    /** Draw a Koch curve from (x, y) heading at angle; return where it ends. */
    private double[] koch(double x, double y, double angle, double length, int depth) {
        t.enter("koch", "depth", depth);
        if (depth == 0) {
            // A plain segment: walk length in the direction of angle.
            double endX = x + length * Fmath.cos(angle);
            double endY = y + length * Fmath.sin(angle);
            plane.extend("curve", endX, endY);
            pieces++;
            t.set("segments", pieces);
            t.exit();
            return new double[] {endX, endY};
        }
        double part = length / 3;
        // Straight, turn left 60, turn right 120, turn left 60: four copies a third the size.
        double[] at = koch(x, y, angle, part, depth - 1);
        at = koch(at[0], at[1], angle + THIRD_TURN, part, depth - 1);
        at = koch(at[0], at[1], angle - THIRD_TURN, part, depth - 1);
        at = koch(at[0], at[1], angle, part, depth - 1);
        t.exit();
        return at;
    }

    /** Draw the Sierpinski triangle inside the triangle with these three corners. */
    private void sierpinski(double[] a, double[] b, double[] c, int depth) {
        t.enter("sierpinski", "depth", depth);
        if (depth == 0) {
            pieces++;
            plane.path("triangle " + pieces, List.of(a, b, c), true, "path");
            t.set("triangles", pieces);
            t.exit();
            return;
        }
        plane.path("splitting", List.of(a, b, c), true, "active");
        double[] ab = {(a[0] + b[0]) / 2, (a[1] + b[1]) / 2};
        double[] bc = {(b[0] + c[0]) / 2, (b[1] + c[1]) / 2};
        double[] ca = {(c[0] + a[0]) / 2, (c[1] + a[1]) / 2};
        // Keep the three corner triangles; the middle one, upside down, is left empty.
        sierpinski(a, ab, ca, depth - 1);
        sierpinski(ab, b, bc, depth - 1);
        sierpinski(ca, bc, c, depth - 1);
        t.exit();
    }

    /** Draw an H centred on (x, y), size wide and tall, then a smaller H-tree on each of its four tips. */
    private void hTree(double x, double y, double size, int depth) {
        t.enter("h_tree", "depth", depth);
        double half = size / 2;
        double west = x - half;
        double east = x + half;
        double north = y + half;
        double south = y - half;
        pieces++;
        // One stroke: down the left bar, across the middle, up the right bar.
        List<double[]> stroke = List.of(new double[] {west, north}, new double[] {west, south}, new double[] {west, y},
                new double[] {east, y}, new double[] {east, north}, new double[] {east, south});
        plane.path("H " + pieces, stroke, false, depth == 0 ? "path" : "tree");
        t.set("H shapes", pieces);
        if (depth > 0) {
            double[][] tips = {{west, north}, {west, south}, {east, north}, {east, south}};
            for (double[] tip : tips) {
                hTree(tip[0], tip[1], half, depth - 1);
            }
        }
        t.exit();
    }

    /** Draw the named fractal at this depth, centred on the plane, and return how many smallest pieces it has. */
    public static int draw(TracedPlane plane, Tracer t, String shape, int depth) {
        RecursiveFractals fractals = new RecursiveFractals(plane, t);
        double width = plane.xMax() - plane.xMin();
        double middleX = plane.xMin() + width / 2;
        double middleY = plane.yMin() + (plane.yMax() - plane.yMin()) / 2;
        double rise = Fmath.sin(THIRD_TURN); // the height of an equilateral triangle with sides of 1
        if (shape.equals("koch")) {
            double size = width * 8 / 10;
            double x = middleX - size / 2;
            double y = middleY - size * rise / 6; // the bump in the middle stands size * rise / 3 high
            plane.extend("curve", x, y);
            fractals.koch(x, y, 0.0, size, depth);
        } else if (shape.equals("snowflake")) {
            // Three Koch curves round a triangle that points down, taken clockwise so that every bump points out.
            double size = width * 7 / 10;
            double x = middleX - size / 2;
            double y = middleY + size * rise / 3;
            plane.extend("curve", x, y);
            double[] at = fractals.koch(x, y, 0.0, size, depth);
            at = fractals.koch(at[0], at[1], -2 * THIRD_TURN, size, depth);
            fractals.koch(at[0], at[1], 2 * THIRD_TURN, size, depth);
        } else if (shape.equals("sierpinski")) {
            double size = width * 8 / 10;
            double left = middleX - size / 2;
            double bottom = middleY - size * rise / 2;
            fractals.sierpinski(new double[] {left, bottom}, new double[] {left + size, bottom},
                    new double[] {middleX, bottom + size * rise}, depth);
            plane.path("splitting", List.of(), false, null);
        } else {
            fractals.hTree(middleX, middleY, width * 45 / 100, depth);
        }
        return fractals.pieces;
    }

    public static void run(Json input, Tracer t) {
        TracedPlane plane = t.plane("plane", input.get("plane"));
        draw(plane, t, input.get("shape").asString(), input.get("depth").asInt());
    }
}
