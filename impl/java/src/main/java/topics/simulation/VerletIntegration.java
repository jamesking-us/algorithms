// Verlet integration: step a simulation forward from the last two positions instead of position and velocity.
//
// Newton's law gives each particle an acceleration a(x). Verlet's rule finds the next position from the current
// one and the one before: x_next = 2x - x_prev + a(x) dt^2. Velocities are never stored; when they are wanted,
// they come from positions: (x_next - x_prev) / (2 dt). The rule is time-reversible and keeps the energy of a
// spring or orbit from drifting, where forward Euler (x += v dt, v += a dt) gains energy every step. Because it
// works on positions, constraints are easy: move the particles back to where they should be, and the velocities
// follow.
package topics.simulation;

import algoviz.Json;
import algoviz.TracedPlane;
import algoviz.TracedPlot;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;

public final class VerletIntegration {
    private VerletIntegration() {}

    private static List<double[]> zip(double[] xs, double[] ys) {
        List<double[]> points = new ArrayList<>();
        for (int i = 0; i < xs.length; i++) {
            points.add(new double[] {xs[i], ys[i]});
        }
        return points;
    }

    /**
     * A particle on a spring to the origin (acceleration -x), stepped by forward Euler and by Verlet side by side.
     * The energy is half the speed squared plus half the distance squared.
     */
    static void oscillator(TracedPlane plane, TracedPlot chart, double x0, double y0, double vx0, double vy0,
                           double dt, int steps) {
        double ex = x0; // Euler keeps position and velocity
        double ey = y0;
        double evx = vx0;
        double evy = vy0;
        int euler = plane.add(ex, ey, "Euler", "dot");
        plane.mark(euler, "active");
        plane.path("Euler path", List.<double[]>of(new double[] {ex, ey}), false, "active");
        chart.add("Euler", 0, 0.5 * (evx * evx + evy * evy) + 0.5 * (ex * ex + ey * ey));
        double x = x0; // Verlet keeps this position and the one before, found by a Taylor step back in time
        double y = y0;
        double px = x - vx0 * dt + 0.5 * -x * dt * dt;
        double py = y - vy0 * dt + 0.5 * -y * dt * dt;
        int verlet = plane.add(x, y, "Verlet", "dot");
        plane.mark(verlet, "tree");
        plane.path("Verlet path", List.<double[]>of(new double[] {x, y}), false, "tree");
        for (int step = 1; step <= steps; step++) {
            double ax = -ex; // forward Euler: move with the old velocity, then update it with the old force
            double ay = -ey;
            ex = ex + evx * dt;
            ey = ey + evy * dt;
            evx = evx + ax * dt;
            evy = evy + ay * dt;
            plane.move(euler, ex, ey);
            plane.extend("Euler path", ex, ey);
            chart.add("Euler", step, 0.5 * (evx * evx + evy * evy) + 0.5 * (ex * ex + ey * ey));
            ax = -x; // Verlet
            ay = -y;
            double nx = 2.0 * x - px + ax * dt * dt;
            double ny = 2.0 * y - py + ay * dt * dt;
            double vx = (nx - px) / (2.0 * dt); // the velocity at the current position, from its neighbours in time
            double vy = (ny - py) / (2.0 * dt);
            chart.add("Verlet", step - 1, 0.5 * (vx * vx + vy * vy) + 0.5 * (x * x + y * y));
            px = x;
            py = y;
            x = nx;
            y = ny;
            plane.move(verlet, x, y);
            plane.extend("Verlet path", x, y);
        }
    }

    /** Acceleration of every particle, {ax, ay}: springs of rest length 0 to each neighbour, and gravity. */
    static double[][] chainForces(double[] xs, double[] ys, double stiffness, double gravity) {
        int n = xs.length;
        double[] ax = new double[n];
        double[] ay = new double[n];
        Arrays.fill(ay, -gravity);
        for (int i = 0; i < n - 1; i++) {
            double fx = stiffness * (xs[i + 1] - xs[i]);
            double fy = stiffness * (ys[i + 1] - ys[i]);
            ax[i] += fx;
            ay[i] += fy;
            ax[i + 1] -= fx;
            ay[i + 1] -= fy;
        }
        return new double[][] {ax, ay};
    }

    /** Energy stored in the springs plus height energy of every particle. */
    static double chainPotential(double[] xs, double[] ys, double stiffness, double gravity) {
        double total = 0.0;
        for (int i = 0; i < xs.length - 1; i++) {
            double dx = xs[i + 1] - xs[i];
            double dy = ys[i + 1] - ys[i];
            total += 0.5 * stiffness * (dx * dx + dy * dy);
        }
        for (double y : ys) {
            total += gravity * y;
        }
        return total;
    }

    /**
     * A chain of springs pinned at both ends, released straight and level. Energy is measured with central
     * differences, so it is the energy at the step before the newest positions.
     */
    static void chain(TracedPlane plane, TracedPlot chart, int n, double spacing, double stiffness, double gravity,
                      double dt, int steps, int showEvery) {
        double[] xs = new double[n];
        double[] ys = new double[n];
        List<Integer> points = new ArrayList<>();
        for (int i = 0; i < n; i++) {
            xs[i] = i * spacing;
            points.add(plane.add(xs[i], ys[i]));
        }
        plane.markAll(List.of(points.get(0), points.get(n - 1)), "pivot");
        plane.markAll(points.subList(1, n - 1), "done");
        plane.path("chain", zip(xs, ys), false, null);
        double[][] a = chainForces(xs, ys, stiffness, gravity);
        double[] pxs = xs.clone(); // released at rest: the previous positions are a Taylor step back in time
        double[] pys = ys.clone();
        for (int i = 1; i < n - 1; i++) {
            pxs[i] = xs[i] - 0.5 * a[0][i] * dt * dt;
            pys[i] = ys[i] - 0.5 * a[1][i] * dt * dt;
        }
        for (int step = 1; step <= steps; step++) {
            a = chainForces(xs, ys, stiffness, gravity);
            double[] nxs = xs.clone();
            double[] nys = ys.clone();
            double kinetic = 0.0;
            for (int i = 1; i < n - 1; i++) { // the ends are pinned
                nxs[i] = 2.0 * xs[i] - pxs[i] + a[0][i] * dt * dt;
                nys[i] = 2.0 * ys[i] - pys[i] + a[1][i] * dt * dt;
                double vx = (nxs[i] - pxs[i]) / (2.0 * dt);
                double vy = (nys[i] - pys[i]) / (2.0 * dt);
                kinetic += 0.5 * (vx * vx + vy * vy);
            }
            if ((step - 1) % showEvery == 0) {
                double potential = chainPotential(xs, ys, stiffness, gravity);
                chart.add("kinetic", step - 1, kinetic);
                chart.add("potential", step - 1, potential);
                chart.add("total", step - 1, kinetic + potential);
            }
            pxs = xs;
            pys = ys;
            xs = nxs;
            ys = nys;
            if (step % showEvery == 0 || step == steps) {
                for (int i = 1; i < n - 1; i++) {
                    plane.move(points.get(i), xs[i], ys[i]);
                }
                plane.path("chain", zip(xs, ys), false, null);
            }
        }
    }

    /**
     * A rope of n particles pinned at its left end, released level. Each link should keep its length; after every
     * Verlet step the links are pulled back towards it a few times (Jakobsen's relaxation, with his
     * square-root-free approximation of the correction).
     */
    static void rope(TracedPlane plane, TracedPlot chart, Tracer t, int n, double length, double gravity, double dt,
                     int steps, int iterations, int showEvery) {
        double[] xs = new double[n];
        double[] ys = new double[n];
        List<Integer> points = new ArrayList<>();
        for (int i = 0; i < n; i++) {
            xs[i] = i * length;
            points.add(plane.add(xs[i], ys[i]));
        }
        double[] pxs = xs.clone(); // released at rest
        double[] pys = ys.clone();
        plane.mark(points.get(0), "pivot");
        plane.markAll(points.subList(1, n), "done");
        plane.path("rope", zip(xs, ys), false, null);
        double worst = 0.0;
        for (int step = 1; step <= steps; step++) {
            for (int i = 1; i < n; i++) {
                double nx = 2.0 * xs[i] - pxs[i];
                double ny = 2.0 * ys[i] - pys[i] - gravity * dt * dt;
                pxs[i] = xs[i];
                pys[i] = ys[i];
                xs[i] = nx;
                ys[i] = ny;
            }
            for (int k = 0; k < iterations; k++) {
                for (int i = 0; i < n - 1; i++) {
                    double dx = xs[i + 1] - xs[i];
                    double dy = ys[i + 1] - ys[i];
                    // (L^2 / (d^2 + L^2) - 1/2) is close to (L - d) / (2d) when d is near L: half the stretch each
                    double f = length * length / (dx * dx + dy * dy + length * length) - 0.5;
                    if (i == 0) { // the pinned end does not move; the other end takes the whole correction
                        xs[i + 1] += 2.0 * f * dx;
                        ys[i + 1] += 2.0 * f * dy;
                    } else {
                        xs[i] -= f * dx;
                        ys[i] -= f * dy;
                        xs[i + 1] += f * dx;
                        ys[i + 1] += f * dy;
                    }
                }
            }
            double stretch = 0.0; // the worst link, as (d^2 - L^2) / L^2: about twice the relative stretch
            for (int i = 0; i < n - 1; i++) {
                double dx = xs[i + 1] - xs[i];
                double dy = ys[i + 1] - ys[i];
                double s = (dx * dx + dy * dy - length * length) / (length * length);
                stretch = Math.max(stretch, Math.max(s, -s));
            }
            worst = Math.max(worst, stretch);
            if (step % showEvery == 0 || step == steps) {
                double kinetic = 0.0;
                double potential = 0.0;
                for (int i = 1; i < n; i++) {
                    double vx = (xs[i] - pxs[i]) / dt; // Verlet's velocity: the last move over the time step
                    double vy = (ys[i] - pys[i]) / dt;
                    kinetic += 0.5 * (vx * vx + vy * vy);
                    potential += gravity * ys[i];
                }
                for (int i = 1; i < n; i++) {
                    plane.move(points.get(i), xs[i], ys[i]);
                }
                plane.path("rope", zip(xs, ys), false, null);
                chart.add("kinetic", step, kinetic);
                chart.add("potential", step, potential);
                chart.add("total", step, kinetic + potential);
                t.set("worst stretch", worst);
            }
        }
    }

    public static void run(Json input, Tracer t) {
        TracedPlane plane = t.plane("plane", input.get("plane"));
        String system = input.get("system").asString();
        double dt = input.get("dt").asDouble();
        t.set("dt", dt);
        if (system.equals("oscillator")) {
            t.legend("active", "Forward Euler");
            t.legend("tree", "Verlet");
            plane.add(0.0, 0.0, "anchor", "diamond");
            TracedPlot orbit = t.plot("energy", List.of("Verlet", "Euler"), "step", "energy");
            oscillator(plane, orbit, input.get("x").asDouble(), input.get("y").asDouble(), input.get("vx").asDouble(),
                    input.get("vy").asDouble(), dt, input.get("steps").asInt());
            return;
        }
        t.legend("pivot", "Pinned");
        t.legend("done", "Particle");
        TracedPlot chart = t.plot("energy", List.of("kinetic", "potential", "total"), "step", "energy");
        int particles = input.get("particles").asInt();
        int steps = input.get("steps").asInt();
        int showEvery = input.get("show_every").asInt();
        if (system.equals("chain")) {
            chain(plane, chart, particles, input.get("spacing").asDouble(), input.get("stiffness").asDouble(),
                    input.get("gravity").asDouble(), dt, steps, showEvery);
        } else {
            rope(plane, chart, t, particles, input.get("length").asDouble(), input.get("gravity").asDouble(), dt,
                    steps, input.get("iterations").asInt(), showEvery);
        }
    }
}
