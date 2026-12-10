// BFGS: a quasi-Newton method that learns the curvature of the function from its own steps.
//
// Keep a matrix H that stands in for the inverse of the Hessian, starting from the identity.
// Each iteration steps along p = −H·g with a backtracking line search, and then corrects H so
// that it maps the change in gradient y back to the step s just taken (H·y = s). No second
// derivative is ever computed, yet near the minimum the steps become Newton steps.
using System.Text.Json;
using Algoviz;

namespace Topics.Optimization;

public static class Bfgs
{
    private const double Ln10 = 2.302585092994046;
    private const double Armijo = 1e-4; // the share of the predicted drop a step must achieve
    private const int MaxHalvings = 40;

    /// <summary>
    /// f = (x − 1)² + valley·(y − bend·x²)². With bend 1 and valley 100 it is Rosenbrock's banana;
    /// with bend 0 a stretched bowl.
    /// </summary>
    public readonly record struct Surface(double Valley, double Bend);

    /// <summary>The function to minimise. Its minimum is 0, at (1, bend).</summary>
    public static double Value(Surface s, double x, double y)
    {
        double r = y - s.Bend * x * x;
        return (x - 1.0) * (x - 1.0) + s.Valley * r * r;
    }

    public static double[] Gradient(Surface s, double x, double y)
    {
        double r = y - s.Bend * x * x;
        return [2.0 * (x - 1.0) - 4.0 * s.Valley * s.Bend * x * r, 2.0 * s.Valley * r];
    }

    /// <summary>Halve the step length from 1 until f drops by at least a small share of what the slope promises.</summary>
    private static double LineSearch(Surface s, double[] x, double[] g, double[] p)
    {
        double here = Value(s, x[0], x[1]);
        double slope = g[0] * p[0] + g[1] * p[1]; // negative along a downhill direction
        double alpha = 1.0;
        for (int k = 0; k < MaxHalvings; k++)
        {
            if (Value(s, x[0] + alpha * p[0], x[1] + alpha * p[1]) <= here + Armijo * alpha * slope)
            {
                break;
            }
            alpha = alpha / 2.0;
        }
        return alpha;
    }

    /// <summary>log₁₀ of the length of the gradient, from its square.</summary>
    private static double SlopeDigits(double[] g)
    {
        double gg = Math.Max(g[0] * g[0] + g[1] * g[1], 1e-32);
        return Fmath.Log(gg) / (2.0 * Ln10);
    }

    /// <summary>
    /// The BFGS update of the inverse Hessian, in place: H ← (I − ρ·s·yᵀ)·H·(I − ρ·y·sᵀ) + ρ·s·sᵀ, ρ = 1 / (yᵀs).
    /// Written out for a symmetric H with v = H·y, this is
    /// H ← H + (yᵀs + yᵀv)·s·sᵀ / (yᵀs)² − (v·sᵀ + s·vᵀ) / (yᵀs).
    /// It is skipped, returning false, when yᵀs is not positive: the update would spoil H.
    /// </summary>
    public static bool Update(double[,] h, double[] s, double[] y)
    {
        double sy = s[0] * y[0] + s[1] * y[1];
        if (sy <= 0.0)
        {
            return false;
        }
        double[] v = [h[0, 0] * y[0] + h[0, 1] * y[1], h[1, 0] * y[0] + h[1, 1] * y[1]];
        double yv = y[0] * v[0] + y[1] * v[1];
        double grow = (sy + yv) / (sy * sy);
        for (int i = 0; i < 2; i++)
        {
            for (int j = 0; j < 2; j++)
            {
                h[i, j] = h[i, j] + grow * s[i] * s[j] - (v[i] * s[j] + s[i] * v[j]) / sy;
            }
        }
        return true;
    }

    private static void ShowH(TracedGrid table, double[,] h)
    {
        for (int i = 0; i < 2; i++)
        {
            for (int j = 0; j < 2; j++)
            {
                table.SetReal(i, j, h[i, j]);
            }
        }
    }

    /// <summary>BFGS and steepest descent (with the same line search) from one start, a step each in turn.</summary>
    public static double[] Race(TracedPlane plane, TracedGrid table, TracedPlot chart, Tracer t, Surface s,
        double[] start, double tolerance, int maxSteps)
    {
        double limit = tolerance * tolerance;
        double[] x = [start[0], start[1]];
        double[] g = Gradient(s, x[0], x[1]);
        var h = new double[,] { { 1.0, 0.0 }, { 0.0, 1.0 } };
        int bfgs = plane.Add(x[0], x[1], "BFGS");
        plane.Path("BFGS trail", [(x[0], x[1])], state: "path");
        chart.Add("BFGS", 0, SlopeDigits(g));
        ShowH(table, h);

        double[] sd = [start[0], start[1]];
        double[] sdG = [g[0], g[1]];
        int descent = plane.Add(sd[0], sd[1], "steepest descent");
        plane.Path("descent trail", [(sd[0], sd[1])], state: "visited");
        chart.Add("steepest descent", 0, SlopeDigits(sdG));

        bool bfgsRunning = g[0] * g[0] + g[1] * g[1] >= limit;
        bool descentRunning = bfgsRunning;
        for (int step = 1; step <= maxSteps; step++)
        {
            if (!bfgsRunning && !descentRunning)
            {
                break;
            }
            if (bfgsRunning)
            {
                double[] p = [-(h[0, 0] * g[0] + h[0, 1] * g[1]), -(h[1, 0] * g[0] + h[1, 1] * g[1])];
                double alpha = LineSearch(s, x, g, p);
                double[] stepS = [alpha * p[0], alpha * p[1]];
                x = [x[0] + stepS[0], x[1] + stepS[1]];
                double[] newG = Gradient(s, x[0], x[1]);
                double[] changeY = [newG[0] - g[0], newG[1] - g[1]];
                g = newG;
                plane.Move(bfgs, x[0], x[1]);
                plane.Extend("BFGS trail", x[0], x[1]);
                table.SetReal(2, 0, stepS[0]);
                table.SetReal(2, 1, stepS[1]);
                table.SetReal(3, 0, changeY[0]);
                table.SetReal(3, 1, changeY[1]);
                if (Update(h, stepS, changeY))
                {
                    ShowH(table, h);
                }
                else
                {
                    t.Note("yᵀs is not positive: keep H as it is");
                }
                chart.Add("BFGS", step, SlopeDigits(g));
                if (g[0] * g[0] + g[1] * g[1] < limit)
                {
                    bfgsRunning = false;
                    plane.Mark(bfgs, "done");
                    t.Set("BFGS stopped after", step);
                }
            }
            if (descentRunning)
            {
                double[] p = [-sdG[0], -sdG[1]];
                double alpha = LineSearch(s, sd, sdG, p);
                sd = [sd[0] + alpha * p[0], sd[1] + alpha * p[1]];
                sdG = Gradient(s, sd[0], sd[1]);
                plane.Move(descent, sd[0], sd[1]);
                plane.Extend("descent trail", sd[0], sd[1]);
                chart.Add("steepest descent", step, SlopeDigits(sdG));
                if (sdG[0] * sdG[0] + sdG[1] * sdG[1] < limit)
                {
                    descentRunning = false;
                    plane.Mark(descent, "done");
                    t.Set("steepest descent stopped after", step);
                }
            }
        }

        if (bfgsRunning || descentRunning)
        {
            t.Note($"Reached the steps limit, {maxSteps}");
        }
        return x;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        JsonElement given = input.GetProperty("surface");
        var s = new Surface(given[0].GetDouble(), given[1].GetDouble());
        TracedPlane plane = t.Plane("landscape", input.GetProperty("plane"));
        plane.SetField(41, 41, (x, y) => Fmath.Log(1.0 + Value(s, x, y)));
        int answer = plane.Add(1.0, s.Bend, "minimum", "diamond");
        plane.Mark(answer, "target");
        t.Legend("path", "BFGS");
        t.Legend("visited", "Steepest descent");
        t.Note("The colours show log(1 + f); the diamond is the minimum");
        TracedGrid table = t.Table("BFGS", ["H row 1", "H row 2", "step s", "gradient change y"], ["x", "y"]);
        TracedPlot chart = t.Plot("slope", ["steepest descent", "BFGS"], "step", "log₁₀ of the slope");
        JsonElement start = input.GetProperty("start");
        Race(plane, table, chart, t, s, [start[0].GetDouble(), start[1].GetDouble()],
            input.GetProperty("tolerance").GetDouble(), input.GetProperty("max_steps").GetInt32());
    }
}
