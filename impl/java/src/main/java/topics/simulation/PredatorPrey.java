// The Lotka-Volterra equations: prey that breed and predators that eat them, integrated with RK4.
//
// With x prey and y predators, x' = alpha * x - beta * x * y (prey breed and are eaten) and
// y' = delta * x * y - gamma * y (predators grow by eating and die off). Neither population settles: plenty of prey
// feeds the predators, the predators eat the prey down, then starve, and the prey recover. In the phase plane of
// (x, y) every solution is a closed orbit round the equilibrium (gamma / delta, alpha / beta), because the quantity
// V = delta * x - gamma * ln x + beta * y - alpha * ln y never changes. Each step of the classical fourth-order
// Runge-Kutta method (RK4) samples the slope four times; Euler's method, shown for comparison, samples it once and
// spirals outwards.
package topics.simulation;

import algoviz.Fmath;
import algoviz.Json;
import algoviz.TracedPlane;
import algoviz.TracedPlot;
import algoviz.Tracer;
import java.util.List;

public final class PredatorPrey {
    private PredatorPrey() {}

    /** The four rates of the Lotka-Volterra equations. */
    record Model(double alpha, double beta, double gamma, double delta) {
        /** {x', y'}: how fast prey and predators change. */
        double[] slope(double x, double y) {
            return new double[] {alpha * x - beta * x * y, delta * x * y - gamma * y};
        }

        /** V = delta * x - gamma * ln x + beta * y - alpha * ln y, the same all along an exact orbit. */
        double conserved(double x, double y) {
            return delta * x - gamma * Fmath.log(x) + beta * y - alpha * Fmath.log(y);
        }
    }

    /** One step along a weighted average of the slopes at the start, twice at the middle and at the end. */
    static double[] rk4Step(Model f, double x, double y, double h) {
        double[] k1 = f.slope(x, y);
        double[] k2 = f.slope(x + h / 2.0 * k1[0], y + h / 2.0 * k1[1]);
        double[] k3 = f.slope(x + h / 2.0 * k2[0], y + h / 2.0 * k2[1]);
        double[] k4 = f.slope(x + h * k3[0], y + h * k3[1]);
        return new double[] {x + h / 6.0 * (k1[0] + 2.0 * k2[0] + 2.0 * k3[0] + k4[0]),
                             y + h / 6.0 * (k1[1] + 2.0 * k2[1] + 2.0 * k3[1] + k4[1])};
    }

    /** Show V, which is only defined while both populations are positive. */
    static void showConserved(Tracer t, String name, Model f, double x, double y) {
        if (x > 0.0 && y > 0.0) {
            t.set(name, f.conserved(x, y));
        }
    }

    /** One step along the slope at the start. */
    static double[] eulerStep(Model f, double x, double y, double h) {
        double[] k = f.slope(x, y);
        return new double[] {x + h * k[0], y + h * k[1]};
    }

    /**
     * Take {@code steps} steps of size h from (x, y), drawing the populations over time and the orbit in the phase
     * plane. With {@code euler}, also follow Euler's method from the same start. Returns where RK4 ends.
     */
    static double[] simulate(Model f, double x, double y, double h, int steps, boolean euler, TracedPlane plane,
                             TracedPlot chart, Tracer t) {
        int now = plane.add(x, y, "now", "dot");
        plane.path("RK4 orbit", List.of(new double[] {x, y}), false, "path");
        chart.add("prey", 0, x);
        chart.add("predators", 0, y);
        showConserved(t, "V (RK4)", f, x, y);
        double ex = x;
        double ey = y;
        if (euler) {
            plane.path("Euler orbit", List.of(new double[] {ex, ey}), false, "pivot");
        }
        for (int step = 1; step <= steps; step++) {
            double[] next = rk4Step(f, x, y, h);
            x = next[0];
            y = next[1];
            plane.extend("RK4 orbit", x, y);
            plane.move(now, x, y);
            chart.add("prey", step * h, x);
            chart.add("predators", step * h, y);
            showConserved(t, "V (RK4)", f, x, y);
            if (euler) {
                double[] drift = eulerStep(f, ex, ey, h);
                ex = drift[0];
                ey = drift[1];
                plane.extend("Euler orbit", ex, ey);
                showConserved(t, "V (Euler)", f, ex, ey);
            }
        }
        return new double[] {x, y};
    }

    public static void run(Json input, Tracer t) {
        t.legend("path", "RK4 orbit");
        t.legend("pivot", "Euler orbit");
        Model f = new Model(input.get("alpha").asDouble(), input.get("beta").asDouble(), input.get("gamma").asDouble(),
                input.get("delta").asDouble());
        TracedPlane plane = t.plane("phase plane", input.get("plane"));
        plane.add(f.gamma() / f.delta(), f.alpha() / f.beta(), "equilibrium", "diamond");
        TracedPlot chart = t.plot("populations", List.of("prey", "predators"), "time", "population");
        double h = input.get("step").asDouble();
        t.set("h", h);
        simulate(f, input.get("prey").asDouble(), input.get("predators").asDouble(), h, input.get("steps").asInt(),
                input.get("euler").asBoolean(), plane, chart, t);
    }
}
