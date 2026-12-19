// Warm-up and learning-rate schedules: the same optimiser and the same peak rate, with the rate changed over time.
//
// Gradient descent with momentum walks down a valley whose walls are steep where the walk starts and gentle
// near the bottom. Every slope it measures has noise added, as a slope measured on a small batch of data has.
// Each schedule is run from the same start with the same noise: constant, warm-up (the rate climbs from zero),
// warm-up then cosine decay (it then falls back to zero), and step decay (it is cut at fixed steps).
package topics.optimization;

import algoviz.Fmath;
import algoviz.Json;
import algoviz.Prng;
import algoviz.TracedPlane;
import algoviz.TracedPlot;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class LearningRateSchedule {
    private LearningRateSchedule() {}

    /**
     * With dx and dy measured from (cx, cy), f = a·dx² + b·dy² + q·dy⁴: a long valley along x whose walls (the
     * dy⁴ term) get steeper the further out you are.
     */
    record Surface(double cx, double cy, double a, double b, double q) {
        static Surface from(Json spec) {
            return new Surface(spec.get(0).asDouble(), spec.get(1).asDouble(), spec.get(2).asDouble(),
                    spec.get(3).asDouble(), spec.get(4).asDouble());
        }

        /** The function to minimise. Lower is better. */
        double value(double x, double y) {
            double dx = x - cx;
            double dy = y - cy;
            return a * dx * dx + b * dy * dy + q * dy * dy * dy * dy;
        }

        /** The slope at a position: how fast the value rises along x and along y. */
        double[] gradient(double x, double y) {
            double dx = x - cx;
            double dy = y - cy;
            return new double[] {2.0 * a * dx, 2.0 * b * dy + 4.0 * q * dy * dy * dy};
        }
    }

    /** The trail of each schedule is drawn in the colour its line has on the charts. */
    private static final String[] TRAIL_COLOURS = {"tree", "active", "done", "pivot"};

    /** The learning rate a schedule gives at a step (steps are numbered from 1). */
    static double rateAt(String schedule, int step, int steps, double peak, int warmup) {
        if (schedule.equals("constant")) {
            return peak;
        }
        if (schedule.equals("step decay")) {
            // Cut to 30% at one third of the run and again at two thirds.
            if (3 * step > 2 * steps) {
                return peak * 0.09;
            }
            if (3 * step > steps) {
                return peak * 0.3;
            }
            return peak;
        }
        if (step <= warmup) {
            return peak * step / warmup; // climbing in equal steps to the peak
        }
        if (schedule.equals("warm-up")) {
            return peak;
        }
        // "warm-up + cosine": half a cosine wave from the peak down to zero at the last step.
        double progress = (double) (step - warmup) / (steps - warmup);
        return peak * 0.5 * (1.0 + Fmath.cos(Fmath.PI * progress));
    }

    /**
     * Whether a step's rate goes on the chart: the first and last steps, both ends of every flat stretch,
     * a peak, and every {@code every}-th step of a slope. That is enough to draw each schedule's true shape.
     */
    static boolean isDrawn(String schedule, int step, int steps, double peak, int warmup, int every) {
        if (step == 1 || step == steps) {
            return true;
        }
        double here = rateAt(schedule, step, steps, peak, warmup);
        double before = rateAt(schedule, step - 1, steps, peak, warmup);
        double after = rateAt(schedule, step + 1, steps, peak, warmup);
        if (here == before && here == after) {
            return false;
        }
        if (here == before || here == after) {
            return true;
        }
        if (here > before && here > after) {
            return true;
        }
        return step % every == 0;
    }

    private static double clamp(double value, double low, double high) {
        return value < low ? low : value > high ? high : value;
    }

    /** One run of gradient descent with momentum. */
    static final class Walker {
        double x;
        double y;
        private double vx = 0.0;
        private double vy = 0.0;
        private final double momentum;

        Walker(double x, double y, double momentum) {
            this.x = x;
            this.y = y;
            this.momentum = momentum;
        }

        void step(double gx, double gy, double rate, TracedPlane plane) {
            vx = momentum * vx - rate * gx;
            vy = momentum * vy - rate * gy;
            // A step that would leave the map stops at its edge.
            x = clamp(x + vx, plane.xMin(), plane.xMax());
            y = clamp(y + vy, plane.yMin(), plane.yMax());
        }
    }

    /** A value in thousandths, rounded, so that small values can be read. */
    static int perMille(double x) {
        return (int) (x * 1000.0 + 0.5);
    }

    public static void run(Json input, Tracer t) {
        Surface surface = Surface.from(input.get("surface"));
        List<String> schedules = new ArrayList<>();
        for (Json name : input.get("schedules").asList()) {
            schedules.add(name.asString());
        }
        int steps = input.get("steps").asInt();
        double peak = input.get("peak").asDouble();
        int warmup = input.get("warmup").asInt();
        int every = input.get("every").asInt();
        double noiseSize = input.get("noise").asDouble();
        Prng prng = new Prng(input.get("seed").asLong());
        // The same noise for every schedule: one pair of numbers per step.
        double[][] noise = new double[steps][];
        for (int n = 0; n < steps; n++) {
            double nx = prng.nextGaussian();
            double ny = prng.nextGaussian();
            noise[n] = new double[] {noiseSize * nx, noiseSize * ny};
        }

        TracedPlane plane = t.plane("valley", input.get("plane"));
        plane.setField(33, 33, surface::value, false);
        TracedPlot rates = t.plot("rate", schedules, "step", "learning rate");
        t.set("peak rate", peak);
        // What each schedule will do to the rate, drawn in full before any walk starts.
        for (String name : schedules) {
            for (int step = 1; step <= steps; step++) {
                if (isDrawn(name, step, steps, peak, warmup, every)) {
                    rates.add(name, step, rateAt(name, step, steps, peak, warmup));
                }
            }
        }
        TracedPlot chart = t.plot("value", schedules, "step", "value");

        int count = schedules.size();
        double startX = input.get("start").get(0).asDouble();
        double startY = input.get("start").get(1).asDouble();
        List<Walker> walkers = new ArrayList<>();
        int[] points = new int[count];
        for (int k = 0; k < count; k++) {
            Walker walker = new Walker(startX, startY, input.get("momentum").asDouble());
            int point = plane.add(walker.x, walker.y, schedules.get(k), "dot");
            plane.group(point, k);
            plane.path(schedules.get(k), List.of(new double[] {walker.x, walker.y}), false, TRAIL_COLOURS[k % 4]);
            chart.add(schedules.get(k), 0, surface.value(walker.x, walker.y));
            walkers.add(walker);
            points[k] = point;
        }

        int tail = steps >= 5 ? steps / 5 : 1; // the last fifth of the run, where a good schedule has settled
        double[] tailTotal = new double[count];
        double[] worst = new double[count]; // the highest value each run reaches after the start
        for (int step = 1; step <= steps; step++) {
            boolean shown = step % every == 0 || step == steps;
            if (shown) {
                t.set("step", step);
            }
            for (int k = 0; k < count; k++) {
                Walker walker = walkers.get(k);
                double rate = rateAt(schedules.get(k), step, steps, peak, warmup);
                double[] slope = surface.gradient(walker.x, walker.y);
                walker.step(slope[0] + noise[step - 1][0], slope[1] + noise[step - 1][1], rate, plane);
                double height = surface.value(walker.x, walker.y);
                if (height > worst[k]) {
                    worst[k] = height;
                }
                if (step > steps - tail) {
                    tailTotal[k] += height;
                }
                if (shown) {
                    plane.move(points[k], walker.x, walker.y);
                    plane.extend(schedules.get(k), walker.x, walker.y);
                    chart.add(schedules.get(k), step, height);
                }
            }
        }

        double startHeight = surface.value(startX, startY);
        for (int k = 0; k < count; k++) {
            t.set(schedules.get(k) + ": highest value x 1000", perMille(worst[k]));
            t.set(schedules.get(k) + ": mean value at the end x 1000", perMille(tailTotal[k] / tail));
        }
        // A run is "thrown" if it ever climbs to more than twice the value it started at.
        List<String> threw = new ArrayList<>();
        List<String> kept = new ArrayList<>();
        boolean explained = true; // whether every thrown run started at the peak rate and every other run started below it
        for (int k = 0; k < count; k++) {
            boolean atPeak = rateAt(schedules.get(k), 1, steps, peak, warmup) == peak;
            if (worst[k] > 2.0 * startHeight) {
                threw.add(schedules.get(k));
                explained = explained && atPeak;
            } else {
                kept.add(schedules.get(k));
                explained = explained && !atPeak;
            }
        }
        if (!threw.isEmpty() && !kept.isEmpty() && explained) {
            t.note("Starting at the peak rate, the first steps overshoot the steep walls (" + String.join(", ", threw)
                    + "); starting small, they do not (" + String.join(", ", kept) + ")");
        } else if (!threw.isEmpty() && !kept.isEmpty()) {
            t.note("Thrown to more than twice the starting value: " + String.join(", ", threw) + ". Not thrown: "
                    + String.join(", ", kept));
        } else if (!threw.isEmpty()) {
            t.note("Every run here is thrown to more than twice its starting value");
        } else {
            t.note("No run is thrown above twice its starting value");
        }
        int best = 0;
        for (int k = 0; k < count; k++) {
            if (tailTotal[k] < tailTotal[best]) {
                best = k;
            }
        }
        if (count > 1) {
            t.note("Over the last " + tail + " steps, " + schedules.get(best) + " stays lowest: "
                    + perMille(tailTotal[best] / tail) + " thousandths on average");
        }
    }
}
