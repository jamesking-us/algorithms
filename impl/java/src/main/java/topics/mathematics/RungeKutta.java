// Runge-Kutta methods: follow the solution of y′ = f(t, y) in steps of size h, comparing Euler's method with RK4.
//
// Euler's method moves along the slope at the start of each step. The classical fourth-order Runge-Kutta
// method (RK4) measures the slope four times, at the start, twice at the middle and at the end, and moves
// along a weighted average of them. Halving h divides Euler's error by about 2 and RK4's by about 16.
package topics.mathematics;

import algoviz.Fmath;
import algoviz.Json;
import algoviz.TracedPlane;
import algoviz.TracedPlot;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class RungeKutta {
    private RungeKutta() {}

    /** y′ = r·y (exponential growth or decay), or y′ = r·y·(1 − y) (logistic growth). */
    public record Equation(String kind, double rate, double t0, double y0) {
        public double slope(double t, double y) {
            if (kind.equals("logistic")) {
                return rate * y * (1.0 - y);
            }
            return rate * y;
        }

        /** The true solution through (t0, y0), worked out on paper, for measuring the error. */
        public double exact(double t) {
            double growth = Fmath.exp(rate * (t - t0));
            if (kind.equals("logistic")) {
                return y0 * growth / (1.0 - y0 + y0 * growth);
            }
            return y0 * growth;
        }
    }

    /** One step along the slope at the start. */
    public static double eulerStep(Equation f, double t, double y, double h) {
        return y + h * f.slope(t, y);
    }

    /** One step along a weighted average of four slopes, each drawn as a short line where it was measured. */
    public static double rk4Step(Equation f, double t, double y, double h, TracedPlane plane) {
        double half = h / 2.0;
        double k1 = f.slope(t, y);
        plane.path("slope k1", slopeMark(t, y, k1, h), false, "active");
        double k2 = f.slope(t + half, y + half * k1);
        plane.path("slope k2", slopeMark(t + half, y + half * k1, k2, h), false, "active");
        double k3 = f.slope(t + half, y + half * k2);
        plane.path("slope k3", slopeMark(t + half, y + half * k2, k3, h), false, "active");
        double k4 = f.slope(t + h, y + h * k3);
        plane.path("slope k4", slopeMark(t + h, y + h * k3, k4, h), false, "active");
        return y + h * (k1 + 2.0 * k2 + 2.0 * k3 + k4) / 6.0;
    }

    /** A short line through (t, y) with the given slope, a quarter of a step to either side. */
    public static List<double[]> slopeMark(double t, double y, double slope, double h) {
        double reach = h / 4.0;
        return List.of(new double[] {t - reach, y - reach * slope}, new double[] {t + reach, y + reach * slope});
    }

    /** log10 of the error, so that each step down the chart is one more correct digit. Zero counts as 1e-16. */
    public static double logError(double estimate, double exact) {
        return Fmath.log(Math.max(Math.abs(estimate - exact), 1e-16)) / Fmath.log(10.0);
    }

    /** Take {@code steps} steps of size h with both methods side by side. Return where each ends. */
    public static double[] solve(Equation f, double h, int steps, TracedPlane plane, TracedPlot chart, Tracer t) {
        double byEuler = f.y0();
        double byRk4 = f.y0();
        plane.path("Euler path", List.<double[]>of(new double[] {f.t0(), byEuler}), false, "rejected");
        plane.path("RK4 path", List.<double[]>of(new double[] {f.t0(), byRk4}), false, "path");
        for (int step = 1; step <= steps; step++) {
            double start = f.t0() + (step - 1) * h; // from t0 each time, so that rounding does not pile up
            byEuler = eulerStep(f, start, byEuler, h);
            plane.extend("Euler path", start + h, byEuler);
            byRk4 = rk4Step(f, start, byRk4, h, plane);
            plane.extend("RK4 path", start + h, byRk4);
            double exact = f.exact(f.t0() + step * h);
            t.set("t", f.t0() + step * h);
            t.set("Euler", byEuler);
            t.set("RK4", byRk4);
            t.set("exact", exact);
            chart.add("Euler", f.t0() + step * h, logError(byEuler, exact));
            chart.add("RK4", f.t0() + step * h, logError(byRk4, exact));
        }
        for (String name : List.of("slope k1", "slope k2", "slope k3", "slope k4")) {
            plane.path(name, List.of(), false, null);
        }
        return new double[] {byEuler, byRk4};
    }

    public static void run(Json input, Tracer t) {
        t.legend("rejected", "Euler");
        t.legend("path", "RK4");
        t.legend("active", "RK4's four slopes");
        Equation f = new Equation(input.get("equation").asString(), input.get("rate").asDouble(),
                input.get("t0").asDouble(), input.get("y0").asDouble());
        double h = input.get("step").asDouble();
        int steps = input.get("steps").asInt();
        TracedPlane plane = t.plane("solution", input.get("plane"));
        int samples = 64;
        List<double[]> curve = new ArrayList<>();
        for (int k = 0; k <= samples; k++) {
            double time = f.t0() + steps * h * k / samples;
            curve.add(new double[] {time, f.exact(time)});
        }
        plane.path("exact solution", curve, false, null);
        TracedPlot chart = t.plot("errors", List.of("Euler", "RK4"), "t", "log10 error");
        solve(f, h, steps, plane, chart, t);
    }
}
