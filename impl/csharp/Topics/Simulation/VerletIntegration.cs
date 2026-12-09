// Verlet integration: step a simulation forward from the last two positions instead of position and velocity.
//
// Newton's law gives each particle an acceleration a(x). Verlet's rule finds the next position from the current
// one and the one before: x_next = 2x - x_prev + a(x) dt^2. Velocities are never stored; when they are wanted,
// they come from positions: (x_next - x_prev) / (2 dt). The rule is time-reversible and keeps the energy of a
// spring or orbit from drifting, where forward Euler (x += v dt, v += a dt) gains energy every step. Because it
// works on positions, constraints are easy: move the particles back to where they should be, and the velocities
// follow.
using System.Text.Json;
using Algoviz;

namespace Topics.Simulation;

public static class VerletIntegration
{
    private static IEnumerable<(double X, double Y)> Zip(double[] xs, double[] ys) => xs.Zip(ys, (x, y) => (x, y)).ToList();

    /// <summary>
    /// A particle on a spring to the origin (acceleration -x), stepped by forward Euler and by Verlet side by side.
    /// The energy is half the speed squared plus half the distance squared.
    /// </summary>
    public static void Oscillator(TracedPlane plane, TracedPlot chart, double x0, double y0, double vx0, double vy0,
                                  double dt, int steps)
    {
        double ex = x0, ey = y0; // Euler keeps position and velocity
        double evx = vx0, evy = vy0;
        int euler = plane.Add(ex, ey, "Euler");
        plane.Mark(euler, "active");
        plane.Path("Euler path", [(ex, ey)], state: "active");
        chart.Add("Euler", 0, 0.5 * (evx * evx + evy * evy) + 0.5 * (ex * ex + ey * ey));
        double x = x0, y = y0; // Verlet keeps this position and the one before, found by a Taylor step back in time
        double px = x - vx0 * dt + 0.5 * -x * dt * dt;
        double py = y - vy0 * dt + 0.5 * -y * dt * dt;
        int verlet = plane.Add(x, y, "Verlet");
        plane.Mark(verlet, "tree");
        plane.Path("Verlet path", [(x, y)], state: "tree");
        for (int step = 1; step <= steps; step++)
        {
            double ax = -ex, ay = -ey; // forward Euler: move with the old velocity, then update it with the old force
            ex = ex + evx * dt;
            ey = ey + evy * dt;
            evx = evx + ax * dt;
            evy = evy + ay * dt;
            plane.Move(euler, ex, ey);
            plane.Extend("Euler path", ex, ey);
            chart.Add("Euler", step, 0.5 * (evx * evx + evy * evy) + 0.5 * (ex * ex + ey * ey));
            ax = -x; // Verlet
            ay = -y;
            double nx = 2.0 * x - px + ax * dt * dt;
            double ny = 2.0 * y - py + ay * dt * dt;
            double vx = (nx - px) / (2.0 * dt); // the velocity at the current position, from its neighbours in time
            double vy = (ny - py) / (2.0 * dt);
            chart.Add("Verlet", step - 1, 0.5 * (vx * vx + vy * vy) + 0.5 * (x * x + y * y));
            (px, py, x, y) = (x, y, nx, ny);
            plane.Move(verlet, x, y);
            plane.Extend("Verlet path", x, y);
        }
    }

    /// <summary>Acceleration of every particle: springs of rest length 0 to each neighbour, and gravity.</summary>
    private static (double[] Ax, double[] Ay) ChainForces(double[] xs, double[] ys, double stiffness, double gravity)
    {
        int n = xs.Length;
        var ax = new double[n];
        var ay = Enumerable.Repeat(-gravity, n).ToArray();
        for (int i = 0; i < n - 1; i++)
        {
            double fx = stiffness * (xs[i + 1] - xs[i]);
            double fy = stiffness * (ys[i + 1] - ys[i]);
            ax[i] += fx;
            ay[i] += fy;
            ax[i + 1] -= fx;
            ay[i + 1] -= fy;
        }
        return (ax, ay);
    }

    /// <summary>Energy stored in the springs plus height energy of every particle.</summary>
    private static double ChainPotential(double[] xs, double[] ys, double stiffness, double gravity)
    {
        double total = 0.0;
        for (int i = 0; i < xs.Length - 1; i++)
        {
            double dx = xs[i + 1] - xs[i];
            double dy = ys[i + 1] - ys[i];
            total += 0.5 * stiffness * (dx * dx + dy * dy);
        }
        foreach (double y in ys)
        {
            total += gravity * y;
        }
        return total;
    }

    /// <summary>
    /// A chain of springs pinned at both ends, released straight and level. Energy is measured with central
    /// differences, so it is the energy at the step before the newest positions.
    /// </summary>
    public static void Chain(TracedPlane plane, TracedPlot chart, int n, double spacing, double stiffness,
                             double gravity, double dt, int steps, int showEvery)
    {
        double[] xs = Enumerable.Range(0, n).Select(i => i * spacing).ToArray();
        double[] ys = new double[n];
        int[] points = Enumerable.Range(0, n).Select(i => plane.Add(xs[i], ys[i])).ToArray();
        plane.MarkAll([points[0], points[n - 1]], "pivot");
        plane.MarkAll(points[1..^1], "done");
        plane.Path("chain", Zip(xs, ys));
        var (ax, ay) = ChainForces(xs, ys, stiffness, gravity);
        double[] pxs = (double[])xs.Clone(); // released at rest: the previous positions are a Taylor step back in time
        double[] pys = (double[])ys.Clone();
        for (int i = 1; i < n - 1; i++)
        {
            pxs[i] = xs[i] - 0.5 * ax[i] * dt * dt;
            pys[i] = ys[i] - 0.5 * ay[i] * dt * dt;
        }
        for (int step = 1; step <= steps; step++)
        {
            (ax, ay) = ChainForces(xs, ys, stiffness, gravity);
            double[] nxs = (double[])xs.Clone();
            double[] nys = (double[])ys.Clone();
            double kinetic = 0.0;
            for (int i = 1; i < n - 1; i++) // the ends are pinned
            {
                nxs[i] = 2.0 * xs[i] - pxs[i] + ax[i] * dt * dt;
                nys[i] = 2.0 * ys[i] - pys[i] + ay[i] * dt * dt;
                double vx = (nxs[i] - pxs[i]) / (2.0 * dt);
                double vy = (nys[i] - pys[i]) / (2.0 * dt);
                kinetic += 0.5 * (vx * vx + vy * vy);
            }
            if ((step - 1) % showEvery == 0)
            {
                double potential = ChainPotential(xs, ys, stiffness, gravity);
                chart.Add("kinetic", step - 1, kinetic);
                chart.Add("potential", step - 1, potential);
                chart.Add("total", step - 1, kinetic + potential);
            }
            (pxs, pys, xs, ys) = (xs, ys, nxs, nys);
            if (step % showEvery == 0 || step == steps)
            {
                for (int i = 1; i < n - 1; i++)
                {
                    plane.Move(points[i], xs[i], ys[i]);
                }
                plane.Path("chain", Zip(xs, ys));
            }
        }
    }

    /// <summary>
    /// A rope of n particles pinned at its left end, released level. Each link should keep its length; after every
    /// Verlet step the links are pulled back towards it a few times (Jakobsen's relaxation, with his
    /// square-root-free approximation of the correction).
    /// </summary>
    public static void Rope(TracedPlane plane, TracedPlot chart, Tracer t, int n, double length, double gravity,
                            double dt, int steps, int iterations, int showEvery)
    {
        double[] xs = Enumerable.Range(0, n).Select(i => i * length).ToArray();
        double[] ys = new double[n];
        double[] pxs = (double[])xs.Clone(); // released at rest
        double[] pys = (double[])ys.Clone();
        int[] points = Enumerable.Range(0, n).Select(i => plane.Add(xs[i], ys[i])).ToArray();
        plane.Mark(points[0], "pivot");
        plane.MarkAll(points[1..], "done");
        plane.Path("rope", Zip(xs, ys));
        double worst = 0.0;
        for (int step = 1; step <= steps; step++)
        {
            for (int i = 1; i < n; i++)
            {
                double nx = 2.0 * xs[i] - pxs[i];
                double ny = 2.0 * ys[i] - pys[i] - gravity * dt * dt;
                (pxs[i], pys[i]) = (xs[i], ys[i]);
                (xs[i], ys[i]) = (nx, ny);
            }
            for (int k = 0; k < iterations; k++)
            {
                for (int i = 0; i < n - 1; i++)
                {
                    double dx = xs[i + 1] - xs[i];
                    double dy = ys[i + 1] - ys[i];
                    // (L^2 / (d^2 + L^2) - 1/2) is close to (L - d) / (2d) when d is near L: half the stretch each
                    double f = length * length / (dx * dx + dy * dy + length * length) - 0.5;
                    if (i == 0) // the pinned end does not move; the other end takes the whole correction
                    {
                        xs[i + 1] += 2.0 * f * dx;
                        ys[i + 1] += 2.0 * f * dy;
                    }
                    else
                    {
                        xs[i] -= f * dx;
                        ys[i] -= f * dy;
                        xs[i + 1] += f * dx;
                        ys[i + 1] += f * dy;
                    }
                }
            }
            double stretch = 0.0; // the worst link, as (d^2 - L^2) / L^2: about twice the relative stretch
            for (int i = 0; i < n - 1; i++)
            {
                double dx = xs[i + 1] - xs[i];
                double dy = ys[i + 1] - ys[i];
                double s = (dx * dx + dy * dy - length * length) / (length * length);
                stretch = Math.Max(stretch, Math.Max(s, -s));
            }
            worst = Math.Max(worst, stretch);
            if (step % showEvery == 0 || step == steps)
            {
                double kinetic = 0.0;
                double potential = 0.0;
                for (int i = 1; i < n; i++)
                {
                    double vx = (xs[i] - pxs[i]) / dt; // Verlet's velocity: the last move over the time step
                    double vy = (ys[i] - pys[i]) / dt;
                    kinetic += 0.5 * (vx * vx + vy * vy);
                    potential += gravity * ys[i];
                }
                for (int i = 1; i < n; i++)
                {
                    plane.Move(points[i], xs[i], ys[i]);
                }
                plane.Path("rope", Zip(xs, ys));
                chart.Add("kinetic", step, kinetic);
                chart.Add("potential", step, potential);
                chart.Add("total", step, kinetic + potential);
                t.Set("worst stretch", worst);
            }
        }
    }

    public static void Run(JsonElement input, Tracer t)
    {
        TracedPlane plane = t.Plane("plane", input.GetProperty("plane"));
        string system = input.GetProperty("system").GetString()!;
        double dt = input.GetProperty("dt").GetDouble();
        t.Set("dt", dt);
        if (system == "oscillator")
        {
            t.Legend("active", "Forward Euler");
            t.Legend("tree", "Verlet");
            plane.Add(0.0, 0.0, "anchor", "diamond");
            TracedPlot orbit = t.Plot("energy", ["Verlet", "Euler"], "step", "energy");
            Oscillator(plane, orbit, input.GetProperty("x").GetDouble(), input.GetProperty("y").GetDouble(),
                       input.GetProperty("vx").GetDouble(), input.GetProperty("vy").GetDouble(), dt,
                       input.GetProperty("steps").GetInt32());
            return;
        }
        t.Legend("pivot", "Pinned");
        t.Legend("done", "Particle");
        TracedPlot chart = t.Plot("energy", ["kinetic", "potential", "total"], "step", "energy");
        int particles = input.GetProperty("particles").GetInt32();
        int steps = input.GetProperty("steps").GetInt32();
        int showEvery = input.GetProperty("show_every").GetInt32();
        if (system == "chain")
        {
            Chain(plane, chart, particles, input.GetProperty("spacing").GetDouble(),
                  input.GetProperty("stiffness").GetDouble(), input.GetProperty("gravity").GetDouble(), dt, steps,
                  showEvery);
        }
        else
        {
            Rope(plane, chart, t, particles, input.GetProperty("length").GetDouble(),
                 input.GetProperty("gravity").GetDouble(), dt, steps, input.GetProperty("iterations").GetInt32(),
                 showEvery);
        }
    }
}
