// Momentum and Adam: gradient descent that remembers its earlier steps, raced against the plain kind.
package topics.optimization;

import algoviz.Json;
import algoviz.TracedPlane;
import algoviz.TracedPlot;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class MomentumAndAdam {
    private MomentumAndAdam() {}

    /**
     * A surface. With dx and dy measured from (cx, cy), f = a·dx² + b·dy² + q·dy⁴.
     * Positive a and b make a bowl. A negative b with a positive q makes a saddle:
     * a ridge along dy = 0 with a trough on either side of it.
     */
    public record Surface(double cx, double cy, double a, double b, double q) {}

    // The trail of each method is drawn in the colour its line has on the chart.
    private static final List<String> TRAIL_COLOURS = List.of("tree", "active", "done");

    /** The function to minimise. Lower is better. */
    public static double value(Surface surface, double x, double y) {
        double dx = x - surface.cx();
        double dy = y - surface.cy();
        return surface.a() * dx * dx + surface.b() * dy * dy + surface.q() * dy * dy * dy * dy;
    }

    /** The slope at a position, as {along x, along y}: how fast the value rises. It points uphill. */
    public static double[] gradient(Surface surface, double x, double y) {
        double dx = x - surface.cx();
        double dy = y - surface.cy();
        return new double[] {2.0 * surface.a() * dx, 2.0 * surface.b() * dy + 4.0 * surface.q() * dy * dy * dy};
    }

    /** A way of turning the gradient where it stands into the step to take, as {along x, along y}. */
    public interface Method {
        double[] step(double gx, double gy);
    }

    /** Plain gradient descent: every step is the rate times the gradient, downhill. */
    public static final class Plain implements Method {
        private final double rate;

        public Plain(double rate) {
            this.rate = rate;
        }

        @Override
        public double[] step(double gx, double gy) {
            return new double[] {-rate * gx, -rate * gy};
        }
    }

    /** Gradient descent with a velocity: each step keeps a fraction of the step before it. */
    public static final class Momentum implements Method {
        private final double rate;
        private final double keep;
        private double vx = 0.0;
        private double vy = 0.0;

        public Momentum(double rate, double keep) {
            this.rate = rate;
            this.keep = keep;
        }

        @Override
        public double[] step(double gx, double gy) {
            // Slopes that keep their sign add up; slopes that keep changing sign cancel.
            vx = keep * vx - rate * gx;
            vy = keep * vy - rate * gy;
            return new double[] {vx, vy};
        }
    }

    /** Adam: for each coordinate, a running mean of the slope divided by its typical size. */
    public static final class Adam implements Method {
        private final double rate;
        private final double beta1;
        private final double beta2;
        private final double epsilon;
        private final double[] mean = {0.0, 0.0}; // running mean of each slope
        private final double[] square = {0.0, 0.0}; // running mean of each slope squared
        private double weight1 = 1.0; // beta1 to the power of the number of steps taken
        private double weight2 = 1.0; // beta2 to the same power

        public Adam(double rate, double beta1, double beta2, double epsilon) {
            this.rate = rate;
            this.beta1 = beta1;
            this.beta2 = beta2;
            this.epsilon = epsilon;
        }

        @Override
        public double[] step(double gx, double gy) {
            weight1 *= beta1;
            weight2 *= beta2;
            double[] slopes = {gx, gy};
            double[] move = {0.0, 0.0};
            for (int k = 0; k < 2; k++) {
                double slope = slopes[k];
                mean[k] = beta1 * mean[k] + (1.0 - beta1) * slope;
                square[k] = beta2 * square[k] + (1.0 - beta2) * slope * slope;
                // Both means start at zero, which drags them low at first. Dividing by one
                // minus the weight undoes exactly that.
                double fairMean = mean[k] / (1.0 - weight1);
                double fairSquare = square[k] / (1.0 - weight2);
                move[k] = -rate * fairMean / (Math.sqrt(fairSquare) + epsilon);
            }
            return move;
        }
    }

    /**
     * Run every method from the same start, one step each in turn. Return where each one ends, as {x, y}.
     *
     * <p>A method has settled, and takes no more steps, once the slope where it stands is below the tolerance.
     */
    public static List<double[]> race(TracedPlane plane, TracedPlot chart, Tracer t, Surface surface, double[] start,
            List<String> names, List<Method> methods, double tolerance, int maxSteps) {
        int count = methods.size();
        double[] xs = new double[count];
        double[] ys = new double[count];
        boolean[] settled = new boolean[count];
        List<Integer> points = new ArrayList<>();
        for (int k = 0; k < count; k++) {
            xs[k] = start[0];
            ys[k] = start[1];
            int point = plane.add(xs[k], ys[k], names.get(k), "dot");
            plane.group(point, k);
            plane.path(names.get(k) + " trail", List.of(new double[] {xs[k], ys[k]}), false, TRAIL_COLOURS.get(k % 3));
            chart.add(names.get(k), 0, value(surface, xs[k], ys[k]));
            points.add(point);
        }

        int running = count;
        for (int step = 1; step <= maxSteps; step++) {
            if (running == 0) {
                break;
            }
            t.set("step", step);
            for (int k = 0; k < count; k++) {
                if (settled[k]) {
                    continue;
                }
                double[] g = gradient(surface, xs[k], ys[k]);
                if (Math.sqrt(g[0] * g[0] + g[1] * g[1]) < tolerance) {
                    settled[k] = true;
                    running--;
                    t.set(names.get(k) + " settled after", step - 1);
                    continue;
                }

                double[] d = methods.get(k).step(g[0], g[1]);
                // A step that would leave the map stops at its edge.
                xs[k] = Math.min(Math.max(xs[k] + d[0], plane.xMin()), plane.xMax());
                ys[k] = Math.min(Math.max(ys[k] + d[1], plane.yMin()), plane.yMax());
                plane.move(points.get(k), xs[k], ys[k]);
                plane.extend(names.get(k) + " trail", xs[k], ys[k]);
                chart.add(names.get(k), step, value(surface, xs[k], ys[k]));
            }
        }

        List<double[]> ends = new ArrayList<>();
        for (int k = 0; k < count; k++) {
            ends.add(new double[] {xs[k], ys[k]});
        }
        return ends;
    }

    public static void run(Json input, Tracer t) {
        Json shape = input.get("surface");
        Surface surface = new Surface(shape.get(0).asDouble(), shape.get(1).asDouble(), shape.get(2).asDouble(),
                shape.get(3).asDouble(), shape.get(4).asDouble());
        TracedPlane plane = t.plane("landscape", input.get("plane"));
        plane.setField(33, 33, (x, y) -> value(surface, x, y), false);
        t.note("Lower is better: all three methods start together and look for the lowest ground");
        List<String> names = List.of("plain", "momentum", "Adam");
        TracedPlot chart = t.plot("value", names, "step", "value");
        List<Method> methods = List.of(
                new Plain(input.get("rate").asDouble()),
                new Momentum(input.get("rate").asDouble(), input.get("momentum").asDouble()),
                new Adam(input.get("adam_rate").asDouble(), input.get("beta1").asDouble(),
                        input.get("beta2").asDouble(), input.get("epsilon").asDouble()));
        double[] start = {input.get("start").get(0).asDouble(), input.get("start").get(1).asDouble()};
        race(plane, chart, t, surface, start, names, methods, input.get("tolerance").asDouble(),
                input.get("max_steps").asInt());
    }
}
