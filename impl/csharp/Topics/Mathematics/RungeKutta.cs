// Runge-Kutta methods: follow the solution of y′ = f(t, y) in steps of size h, comparing Euler's method with RK4.
//
// Euler's method moves along the slope at the start of each step. The classical fourth-order Runge-Kutta
// method (RK4) measures the slope four times, at the start, twice at the middle and at the end, and moves
// along a weighted average of them. Halving h divides Euler's error by about 2 and RK4's by about 16.
using System.Text.Json;
using Algoviz;

namespace Topics.Mathematics;

public static class RungeKutta
{
    /// <summary>y′ = r·y (exponential growth or decay), or y′ = r·y·(1 − y) (logistic growth).</summary>
    public sealed record Equation(string Kind, double Rate, double T0, double Y0)
    {
        public double Slope(double t, double y) => Kind == "logistic" ? Rate * y * (1.0 - y) : Rate * y;

        /// <summary>The true solution through (t0, y0), worked out on paper, for measuring the error.</summary>
        public double Exact(double t)
        {
            double growth = Fmath.Exp(Rate * (t - T0));
            if (Kind == "logistic")
            {
                return Y0 * growth / (1.0 - Y0 + Y0 * growth);
            }
            return Y0 * growth;
        }
    }

    /// <summary>One step along the slope at the start.</summary>
    public static double EulerStep(Equation f, double t, double y, double h) => y + h * f.Slope(t, y);

    /// <summary>One step along a weighted average of four slopes, each drawn as a short line where it was measured.</summary>
    public static double Rk4Step(Equation f, double t, double y, double h, TracedPlane plane)
    {
        double half = h / 2.0;
        double k1 = f.Slope(t, y);
        plane.Path("slope k1", SlopeMark(t, y, k1, h), state: "active");
        double k2 = f.Slope(t + half, y + half * k1);
        plane.Path("slope k2", SlopeMark(t + half, y + half * k1, k2, h), state: "active");
        double k3 = f.Slope(t + half, y + half * k2);
        plane.Path("slope k3", SlopeMark(t + half, y + half * k2, k3, h), state: "active");
        double k4 = f.Slope(t + h, y + h * k3);
        plane.Path("slope k4", SlopeMark(t + h, y + h * k3, k4, h), state: "active");
        return y + h * (k1 + 2.0 * k2 + 2.0 * k3 + k4) / 6.0;
    }

    /// <summary>A short line through (t, y) with the given slope, a quarter of a step to either side.</summary>
    public static List<(double X, double Y)> SlopeMark(double t, double y, double slope, double h)
    {
        double reach = h / 4.0;
        return [(t - reach, y - reach * slope), (t + reach, y + reach * slope)];
    }

    /// <summary>log10 of the error, so that each step down the chart is one more correct digit. Zero counts as 1e-16.</summary>
    public static double LogError(double estimate, double exact) =>
        Fmath.Log(Math.Max(Math.Abs(estimate - exact), 1e-16)) / Fmath.Log(10.0);

    /// <summary>Take <paramref name="steps"/> steps of size h with both methods side by side. Return where each ends.</summary>
    public static (double Euler, double Rk4) Solve(Equation f, double h, int steps, TracedPlane plane, TracedPlot chart, Tracer t)
    {
        double byEuler = f.Y0;
        double byRk4 = f.Y0;
        plane.Path("Euler path", [(f.T0, byEuler)], state: "rejected");
        plane.Path("RK4 path", [(f.T0, byRk4)], state: "path");
        for (int step = 1; step <= steps; step++)
        {
            double start = f.T0 + (step - 1) * h; // from t0 each time, so that rounding does not pile up
            byEuler = EulerStep(f, start, byEuler, h);
            plane.Extend("Euler path", start + h, byEuler);
            byRk4 = Rk4Step(f, start, byRk4, h, plane);
            plane.Extend("RK4 path", start + h, byRk4);
            double exact = f.Exact(f.T0 + step * h);
            t.Set("t", f.T0 + step * h);
            t.Set("Euler", byEuler);
            t.Set("RK4", byRk4);
            t.Set("exact", exact);
            chart.Add("Euler", f.T0 + step * h, LogError(byEuler, exact));
            chart.Add("RK4", f.T0 + step * h, LogError(byRk4, exact));
        }
        foreach (string name in new[] { "slope k1", "slope k2", "slope k3", "slope k4" })
        {
            plane.Path(name, []);
        }
        return (byEuler, byRk4);
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("rejected", "Euler");
        t.Legend("path", "RK4");
        t.Legend("active", "RK4's four slopes");
        var f = new Equation(input.GetProperty("equation").GetString()!, input.GetProperty("rate").GetDouble(),
            input.GetProperty("t0").GetDouble(), input.GetProperty("y0").GetDouble());
        double h = input.GetProperty("step").GetDouble();
        int steps = input.GetProperty("steps").GetInt32();
        TracedPlane plane = t.Plane("solution", input.GetProperty("plane"));
        const int samples = 64;
        var curve = new List<(double X, double Y)>();
        for (int k = 0; k <= samples; k++)
        {
            double time = f.T0 + steps * h * k / samples;
            curve.Add((time, f.Exact(time)));
        }
        plane.Path("exact solution", curve);
        TracedPlot chart = t.Plot("errors", ["Euler", "RK4"], "t", "log10 error");
        Solve(f, h, steps, plane, chart, t);
    }
}
