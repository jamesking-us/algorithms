// CORDIC: compute the cosine and sine of an angle with nothing but shifts, additions and a small table.
//
// Rotate the vector (1, 0) towards the angle in steps of ±atan(2^−i), for i = 0, 1, 2, ... A rotation by
// atan(2^−i) multiplies by cos(atan(2^−i)) and adds 2^−i times the swapped vector; leave out the cosine
// factor and what remains is a shift and an add. Each step turns whichever way reduces the angle still
// to go. The steps skipped the same factor every time, so at the end the vector is too long by a known
// gain, 1/K ≈ 1.6468, and one multiplication by K puts it back on the unit circle.
//
// Numbers are fixed point, as in hardware: whole numbers in units of 2^−16.
package topics.mathematics;

import algoviz.Fmath;
import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.TracedPlane;
import algoviz.TracedPlot;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class Cordic {
    private Cordic() {}

    private static final int BITS = 16;
    private static final long ONE = 1L << BITS; // 1.0 in fixed point
    /** atan(2^−i) in units of 2^−16 radians, for i = 0 .. 15: the table a CORDIC unit keeps in ROM. */
    private static final long[] ANGLES = {51472, 30386, 16055, 8150, 4091, 2047, 1024, 512, 256, 128, 64, 32, 16, 8, 4, 2};
    private static final long QUARTER_TURN = 102944; // π/2 in units of 2^−16
    // The columns of the steps table.
    private static final int ATAN = 0;
    private static final int D = 1;
    private static final int X = 2;
    private static final int Y = 3;
    private static final int LEFT = 4;

    /**
     * The square root by Newton's iteration.
     * Written out, with a fixed number of steps, so that all four languages of this site compute
     * exactly the same digits. In your own code, call the library's sqrt.
     */
    public static double squareRoot(double value) {
        if (value <= 0.0) {
            return 0.0;
        }
        double root = (value + 1.0) / 2.0; // never below the true root
        for (int step = 0; step < 60; step++) {
            root = (root + value / root) / 2.0;
        }
        return root;
    }

    /** K = the product of cos(atan(2^−i)) = 1/√(1 + 2^−2i) over the steps, in fixed point. */
    public static long gain(int steps) {
        double k = 1.0;
        double scale = 1.0;
        for (int i = 0; i < steps; i++) {
            k /= squareRoot(1.0 + scale * scale);
            scale /= 2.0;
        }
        return (long) (k * ONE + 0.5);
    }

    /** A fixed-point number as a double. */
    private static double real(long value) {
        return (double) value / (double) ONE;
    }

    /** A fixed-point angle in radians, in degrees. */
    private static double degrees(long angle) {
        return real(angle) * 180.0 / Fmath.PI;
    }

    /**
     * Return (cos, sin) of the fixed-point angle, in fixed point. |angle| must be at most π.
     * With prescale the vector starts at (K, 0) instead of (1, 0), as in hardware, and comes out the right
     * length without the final multiplication.
     */
    public static long[] cordic(long angle, int steps, boolean prescale, TracedGrid table, TracedPlane plane,
            TracedPlot chart, Tracer t) {
        long k = gain(steps);
        t.set("K", real(k));
        long x = prescale ? k : ONE;
        long y = 0;
        long z = angle; // the angle still to turn
        // The steps can turn at most about 99.9°: reach the rest of the circle with an exact quarter turn first.
        if (z > QUARTER_TURN) {
            long oldX = x;
            x = -y;
            y = oldX;
            z -= QUARTER_TURN;
            t.note("More than 90° to go: turn a quarter first, which only swaps x and y");
        } else if (z < -QUARTER_TURN) {
            long oldX = x;
            x = y;
            y = -oldX;
            z += QUARTER_TURN;
            t.note("More than 90° the other way: turn a quarter first, which only swaps x and y");
        }
        int tip = plane.add(real(x), real(y), "start", "dot");
        plane.path("vector", List.of(new double[] {0.0, 0.0}, new double[] {real(x), real(y)}), false, "active");
        chart.add("angle left", 0, degrees(z));
        for (int i = 0; i < steps; i++) {
            int d = z >= 0 ? 1 : -1; // turn towards the target
            table.setReal(i, ATAN, degrees(ANGLES[i]));
            table.set(i, D, d);
            long nextX = x - d * (y >> i); // rotate by d·atan(2^−i) and stretch by √(1 + 2^−2i)
            long nextY = y + d * (x >> i);
            x = nextX;
            y = nextY;
            z -= d * ANGLES[i];
            table.setReal(i, X, real(x));
            table.setReal(i, Y, real(y));
            table.setReal(i, LEFT, degrees(z));
            chart.add("angle left", i + 1, degrees(z));
            plane.mark(tip, "visited");
            tip = plane.add(real(x), real(y), String.valueOf(i + 1), "dot");
            plane.path("vector", List.of(new double[] {0.0, 0.0}, new double[] {real(x), real(y)}), false, "active");
        }
        if (!prescale) {
            t.set("length", squareRoot(real(x) * real(x) + real(y) * real(y)));
            x = (x * k) >> BITS; // undo the stretching of all the steps at once
            y = (y * k) >> BITS;
            t.note("Multiply by K to undo the stretch of every step: the vector returns to the unit circle");
        } else {
            t.note("The vector started K long, so the stretch of the steps has brought it to the unit circle");
        }
        plane.mark(tip, "visited");
        tip = plane.add(real(x), real(y), "cos, sin", "diamond");
        plane.mark(tip, "path");
        plane.path("vector", List.of(new double[] {0.0, 0.0}, new double[] {real(x), real(y)}), false, "path");
        t.set("cos", real(x));
        t.set("sin", real(y));
        return new long[] {x, y};
    }

    /** Points around the circle of radius 1, where the answer lies. */
    public static List<double[]> unitCircle(int segments) {
        List<double[]> circle = new ArrayList<>();
        for (int k = 0; k < segments; k++) {
            double angle = 2.0 * Fmath.PI * k / segments;
            circle.add(new double[] {Fmath.cos(angle), Fmath.sin(angle)});
        }
        return circle;
    }

    public static void run(Json input, Tracer t) {
        t.legend("active", "Vector");
        t.legend("path", "Result");
        int steps = input.get("steps").asInt();
        double radians = input.get("degrees").asDouble() * Fmath.PI / 180.0;
        long angle = radians >= 0 ? (long) (radians * ONE + 0.5) : -(long) (-radians * ONE + 0.5);
        t.set("angle", input.get("degrees").asDouble());
        TracedPlane plane = t.plane("rotation", input.get("plane"));
        plane.path("unit circle", unitCircle(48), true, null);
        plane.path("target", List.of(new double[] {0.0, 0.0},
                new double[] {1.2 * Fmath.cos(radians), 1.2 * Fmath.sin(radians)}), false, null);
        List<String> rows = new ArrayList<>();
        for (int i = 0; i < steps; i++) {
            rows.add(String.valueOf(i));
        }
        TracedGrid table = t.table("steps", rows, List.of("atan 2^-i (°)", "d", "x", "y", "angle left (°)"));
        TracedPlot chart = t.plot("angle", List.of("angle left"), "step", "degrees");
        boolean prescale = input.has("prescale") && input.get("prescale").asBoolean();
        cordic(angle, steps, prescale, table, plane, chart, t);
    }
}
