// Fourier epicycles: redraw a closed outline with a chain of rotating circles.
//
// Read the outline's n points as complex numbers z = x + iy and take their discrete Fourier transform by
// the direct sum. Coefficient c_k is a circle: its size is the radius, its angle is where the radius
// starts, and k is how many times it turns while the outline is traced once (backwards for the upper half
// of the k). Joined tip to tail and all turning at once, the n circles pass through every point. Keeping
// only the largest few gives the closest outline that so few circles can draw.
package topics.mathematics;

import algoviz.Fmath;
import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.TracedPlane;
import algoviz.TracedPlot;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

/** The transform of an outline, and the circles it stands for, largest first. */
public final class FourierEpicycles {
    private static final double TAU = 6.283185307179586;
    private static final int ROWS = 8; // how many of the largest circles the table lists
    private static final int TURNS = 0, RADIUS = 1; // its columns

    /**
     * The square root by Newton's iteration, written out so that all four languages get the same digits.
     *
     * <p>Starting above the root, each step at least halves the distance to it, and 60 steps are plenty for the
     * sizes met here. In your own code, call the library's sqrt.
     */
    public static double squareRoot(double value) {
        if (value <= 0.0) {
            return 0.0;
        }
        double root = (value + 1.0) / 2.0; // never below the true root
        for (int i = 0; i < 60; i++) {
            root = (root + value / root) / 2.0;
        }
        return root;
    }

    /** A number that is not negative, to two decimal places. */
    public static String twoPlaces(double value) {
        int hundredths = (int) (value * 100.0 + 0.5);
        return hundredths / 100 + "." + hundredths / 10 % 10 + hundredths % 10;
    }

    private final double[] xs;
    private final double[] ys;
    private final int n;
    private final double[] re;
    private final double[] im;
    private final List<Integer> order = new ArrayList<>();

    public FourierEpicycles(double[] xs, double[] ys) {
        this.xs = xs;
        this.ys = ys;
        this.n = xs.length;
        this.re = new double[n];
        this.im = new double[n];
        transform();
        // The circles in order of size. Coefficient 0 does not turn: it is the centre everything hangs from.
        for (int k = 1; k < n; k++) {
            order.add(k);
        }
        order.sort((a, b) -> {
            int bySize = Double.compare(size2(b), size2(a));
            return bySize != 0 ? bySize : Integer.compare(a, b);
        });
    }

    /** c_k = (1/n) * the sum over j of z_j * e^(-2 pi i k j / n), for every k. */
    private void transform() {
        for (int k = 0; k < n; k++) {
            double sumRe = 0.0;
            double sumIm = 0.0;
            for (int j = 0; j < n; j++) {
                double angle = TAU * (k * j % n) / n;
                double c = Fmath.cos(angle);
                double s = Fmath.sin(angle);
                sumRe += xs[j] * c + ys[j] * s; // (x + iy)(c - is)
                sumIm += ys[j] * c - xs[j] * s;
            }
            re[k] = sumRe / n;
            im[k] = sumIm / n;
        }
    }

    /** The k of the circle that is i-th in size. */
    public int order(int i) {
        return order.get(i);
    }

    /** The squared radius of circle k. */
    public double size2(int k) {
        return re[k] * re[k] + im[k] * im[k];
    }

    /** How often circle k turns per trip round the outline: the upper half of the k turn backwards. */
    public int turns(int k) {
        return k <= n / 2 ? k : k - n;
    }

    /**
     * The joints of the chain of the largest {@code circles} circles, {@code step} of {@code steps} of the way
     * round: the centre, then the end of each radius in turn. The last joint is the pen.
     */
    public List<double[]> chain(int circles, int step, int steps) {
        double x = re[0];
        double y = im[0];
        List<double[]> joints = new ArrayList<>();
        joints.add(new double[] {x, y});
        int count = Math.min(circles, order.size());
        for (int i = 0; i < count; i++) {
            int k = order.get(i);
            int turning = turns(k);
            double angle = TAU * (Math.abs(turning) * step % steps) / steps;
            double c = Fmath.cos(angle);
            double s = turning >= 0 ? Fmath.sin(angle) : -Fmath.sin(angle);
            x += re[k] * c - im[k] * s; // (re + i im)(c + is)
            y += re[k] * s + im[k] * c;
            joints.add(new double[] {x, y});
        }
        return joints;
    }

    /** The root-mean-square distance from the outline's points to where the pen is at their moments. */
    public double error(int circles) {
        double total = 0.0;
        for (int j = 0; j < n; j++) {
            List<double[]> joints = chain(circles, j, n);
            double x = joints.get(joints.size() - 1)[0];
            double y = joints.get(joints.size() - 1)[1];
            total += (x - xs[j]) * (x - xs[j]) + (y - ys[j]) * (y - ys[j]);
        }
        return squareRoot(total / n);
    }

    private static double least(double[] values) {
        double best = values[0];
        for (double v : values) {
            if (v < best) {
                best = v;
            }
        }
        return best;
    }

    private static double most(double[] values) {
        double best = values[0];
        for (double v : values) {
            if (v > best) {
                best = v;
            }
        }
        return best;
    }

    /** How far (x, y) lies outside the smallest upright box round the outline; 0 if it is inside. */
    private double outside(double x, double y) {
        double over = 0.0;
        for (double gap : new double[] {least(xs) - x, x - most(xs), least(ys) - y, y - most(ys)}) {
            if (gap > over) {
                over = gap;
            }
        }
        return over;
    }

    /**
     * Turn the chain once, drawing it every few steps and the pen's path at every step. Returns how far the pen
     * strays outside the outline's box.
     */
    private double draw(int circles, int steps, int armEvery, TracedPlane plane) {
        plane.path("pen", List.of(), false, "path");
        double strayed = 0.0;
        for (int step = 0; step <= steps; step++) {
            List<double[]> joints = chain(circles, step % steps, steps);
            if (step % armEvery == 0) {
                plane.path("chain", joints, false, "active");
            }
            double x = joints.get(joints.size() - 1)[0];
            double y = joints.get(joints.size() - 1)[1];
            plane.extend("pen", x, y);
            double over = outside(x, y);
            if (over > strayed) {
                strayed = over;
            }
        }
        return strayed;
    }

    public static void run(Json input, Tracer t) {
        t.legend("active", "Chain of radii");
        t.legend("path", "Path of the pen");
        t.legend("done", "Circle in use");
        List<Json> points = input.get("points").asList();
        double[] xs = new double[points.size()];
        double[] ys = new double[points.size()];
        List<double[]> outline = new ArrayList<>();
        for (int i = 0; i < xs.length; i++) {
            xs[i] = points.get(i).get(0).asDouble();
            ys[i] = points.get(i).get(1).asDouble();
            outline.add(new double[] {xs[i], ys[i]});
        }
        TracedPlane plane = t.plane("drawing", input.get("plane"));
        plane.path("outline", outline, true, null);
        FourierEpicycles epicycles = new FourierEpicycles(xs, ys);
        int rows = Math.min(ROWS, xs.length - 1);
        List<String> names = new ArrayList<>();
        for (int i = 0; i < rows; i++) {
            names.add(String.valueOf(i + 1));
        }
        TracedGrid table = t.table("circles", names, List.of("turns", "radius"));
        TracedPlot chart = t.plot("error", List.of("rms error"), "circles", "distance");
        t.set("points", xs.length);
        for (int i = 0; i < rows; i++) {
            int k = epicycles.order(i);
            table.set(i, TURNS, epicycles.turns(k));
            double radius = squareRoot(epicycles.size2(k));
            table.setReal(i, RADIUS, (int) (radius * 100.0 + 0.5) / 100.0); // to two places
        }
        chart.add("rms error", 0, epicycles.error(0));
        int steps = input.get("steps").asInt();
        int armEvery = input.get("arm_every").asInt();
        int used = 0;
        for (Json item : input.get("circles").asList()) {
            int circles = item.asInt();
            t.set("circles", circles);
            for (int i = used; i < Math.min(circles, rows); i++) {
                table.mark(i, TURNS, "done");
            }
            for (int i = Math.min(circles, rows); i < used; i++) {
                table.mark(i, TURNS, "idle");
            }
            used = Math.min(circles, rows);
            double strayed = epicycles.draw(circles, steps, armEvery, plane);
            chart.add("rms error", circles, epicycles.error(circles));
            t.set("furthest outside the outline's box", twoPlaces(strayed));
        }
    }
}
