// The Lotka-Volterra equations: prey that breed and predators that eat them, integrated with RK4.
//
// With x prey and y predators, x' = alpha * x - beta * x * y (prey breed and are eaten) and
// y' = delta * x * y - gamma * y (predators grow by eating and die off). Neither population settles: plenty of prey
// feeds the predators, the predators eat the prey down, then starve, and the prey recover. In the phase plane of
// (x, y) every solution is a closed orbit round the equilibrium (gamma / delta, alpha / beta), because the quantity
// V = delta * x - gamma * ln x + beta * y - alpha * ln y never changes. Each step of the classical fourth-order
// Runge-Kutta method (RK4) samples the slope four times; Euler's method, shown for comparison, samples it once and
// spirals outwards.
using System.Text.Json;
using Algoviz;

namespace Topics.Simulation;

public static class PredatorPrey
{
    /// <summary>The four rates of the Lotka-Volterra equations.</summary>
    public sealed record Model(double Alpha, double Beta, double Gamma, double Delta)
    {
        /// <summary>(x', y'): how fast prey and predators change.</summary>
        public (double X, double Y) Slope(double x, double y) => (Alpha * x - Beta * x * y, Delta * x * y - Gamma * y);

        /// <summary>V = delta * x - gamma * ln x + beta * y - alpha * ln y, the same all along an exact orbit.</summary>
        public double Conserved(double x, double y) =>
            Delta * x - Gamma * Fmath.Log(x) + Beta * y - Alpha * Fmath.Log(y);
    }

    /// <summary>One step along a weighted average of the slopes at the start, twice at the middle and at the end.</summary>
    public static (double X, double Y) Rk4Step(Model f, double x, double y, double h)
    {
        var (kx1, ky1) = f.Slope(x, y);
        var (kx2, ky2) = f.Slope(x + h / 2.0 * kx1, y + h / 2.0 * ky1);
        var (kx3, ky3) = f.Slope(x + h / 2.0 * kx2, y + h / 2.0 * ky2);
        var (kx4, ky4) = f.Slope(x + h * kx3, y + h * ky3);
        return (x + h / 6.0 * (kx1 + 2.0 * kx2 + 2.0 * kx3 + kx4), y + h / 6.0 * (ky1 + 2.0 * ky2 + 2.0 * ky3 + ky4));
    }

    /// <summary>Show V, which is only defined while both populations are positive.</summary>
    private static void ShowConserved(Tracer t, string name, Model f, double x, double y)
    {
        if (x > 0.0 && y > 0.0)
        {
            t.Set(name, f.Conserved(x, y));
        }
    }

    /// <summary>One step along the slope at the start.</summary>
    public static (double X, double Y) EulerStep(Model f, double x, double y, double h)
    {
        var (kx, ky) = f.Slope(x, y);
        return (x + h * kx, y + h * ky);
    }

    /// <summary>
    /// Take <paramref name="steps"/> steps of size h from (x, y), drawing the populations over time and the orbit in
    /// the phase plane. With <paramref name="euler"/>, also follow Euler's method from the same start. Returns where
    /// RK4 ends.
    /// </summary>
    public static (double X, double Y) Simulate(Model f, double x, double y, double h, int steps, bool euler,
                                                TracedPlane plane, TracedPlot chart, Tracer t)
    {
        int now = plane.Add(x, y, "now");
        plane.Path("RK4 orbit", [(x, y)], state: "path");
        chart.Add("prey", 0, x);
        chart.Add("predators", 0, y);
        ShowConserved(t, "V (RK4)", f, x, y);
        double ex = x, ey = y;
        if (euler)
        {
            plane.Path("Euler orbit", [(ex, ey)], state: "pivot");
        }
        for (int step = 1; step <= steps; step++)
        {
            (x, y) = Rk4Step(f, x, y, h);
            plane.Extend("RK4 orbit", x, y);
            plane.Move(now, x, y);
            chart.Add("prey", step * h, x);
            chart.Add("predators", step * h, y);
            ShowConserved(t, "V (RK4)", f, x, y);
            if (euler)
            {
                (ex, ey) = EulerStep(f, ex, ey, h);
                plane.Extend("Euler orbit", ex, ey);
                ShowConserved(t, "V (Euler)", f, ex, ey);
            }
        }
        return (x, y);
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("path", "RK4 orbit");
        t.Legend("pivot", "Euler orbit");
        var f = new Model(input.GetProperty("alpha").GetDouble(), input.GetProperty("beta").GetDouble(),
                          input.GetProperty("gamma").GetDouble(), input.GetProperty("delta").GetDouble());
        TracedPlane plane = t.Plane("phase plane", input.GetProperty("plane"));
        plane.Add(f.Gamma / f.Delta, f.Alpha / f.Beta, "equilibrium", "diamond");
        TracedPlot chart = t.Plot("populations", ["prey", "predators"], "time", "population");
        double h = input.GetProperty("step").GetDouble();
        t.Set("h", h);
        Simulate(f, input.GetProperty("prey").GetDouble(), input.GetProperty("predators").GetDouble(), h,
                 input.GetProperty("steps").GetInt32(), input.GetProperty("euler").GetBoolean(), plane, chart, t);
    }
}
