// Newton's method for minimization: model the function by its quadratic bowl and jump to the bottom.
//
// At each point take the gradient g and the Hessian H (the second derivatives) and solve
// H·d = −g for the step d. Near a minimum this squares the error at every step. Where H is not
// positive definite the bowl is a saddle or a cap and the jump goes the wrong way; the damped
// version then adds a multiple of the identity to H, and halves the step until f goes down.
using System.Text.Json;
using Algoviz;

namespace Topics.Optimization;

public static class NewtonOptimization
{
    private const double Ln10 = 2.302585092994046;
    private const int MaxHalvings = 30;

    /// <summary>
    /// f = well·(x² − 1)² + pull·(x − 1)² + valley·(y − bend·x²)²: a double well in x, a pull towards
    /// x = 1, and a valley along the curve y = bend·x².
    /// </summary>
    public readonly record struct Surface(double Well, double Pull, double Valley, double Bend);

    /// <summary>The function to minimise. Lower is better.</summary>
    public static double Value(Surface s, double x, double y)
    {
        double w = x * x - 1.0;
        double r = y - s.Bend * x * x;
        return s.Well * w * w + s.Pull * (x - 1.0) * (x - 1.0) + s.Valley * r * r;
    }

    /// <summary>The first derivatives: which way and how steeply f rises.</summary>
    public static (double Gx, double Gy) Gradient(Surface s, double x, double y)
    {
        double r = y - s.Bend * x * x;
        double gx = 4.0 * s.Well * x * (x * x - 1.0) + 2.0 * s.Pull * (x - 1.0) - 4.0 * s.Valley * s.Bend * x * r;
        double gy = 2.0 * s.Valley * r;
        return (gx, gy);
    }

    /// <summary>The second derivatives (hxx, hxy, hyy): how the slope itself changes. H is symmetric.</summary>
    public static (double Hxx, double Hxy, double Hyy) Hessian(Surface s, double x, double y)
    {
        double r = y - s.Bend * x * x;
        double hxx = s.Well * (12.0 * x * x - 4.0) + 2.0 * s.Pull - 4.0 * s.Valley * s.Bend * r
            + 8.0 * s.Valley * s.Bend * s.Bend * x * x;
        double hxy = -4.0 * s.Valley * s.Bend * x;
        double hyy = 2.0 * s.Valley;
        return (hxx, hxy, hyy);
    }

    /// <summary>What the quadratic model looks like, from the signs of det H and hxx.</summary>
    private static string Shape(double hxx, double hxy, double hyy)
    {
        double det = hxx * hyy - hxy * hxy;
        if (det > 0)
        {
            return hxx > 0 ? "positive definite: a bowl" : "negative definite: a cap";
        }
        return det < 0 ? "indefinite: a saddle" : "singular: a trough";
    }

    /// <summary>log₁₀ of the length of the gradient, from its square, so that no square root is needed.</summary>
    private static double SlopeDigits(double gx, double gy)
    {
        double gg = Math.Max(gx * gx + gy * gy, 1e-32);
        return Fmath.Log(gg) / (2.0 * Ln10);
    }

    private static double Clamp(double v, double low, double high) => Math.Min(Math.Max(v, low), high);

    private static void Show(TracedGrid table, int row, double a, double b)
    {
        table.SetReal(row, 0, a);
        table.SetReal(row, 1, b);
    }

    /// <summary>Newton's method and gradient descent from the same start, a step each in turn. Returns Newton's point.</summary>
    public static (double X, double Y) Race(TracedPlane plane, TracedGrid table, TracedPlot chart, Tracer t, Surface s,
        double startX, double startY, bool damped, double rate, double tolerance, int maxSteps)
    {
        double limit = tolerance * tolerance; // compare squared lengths, so no square root is needed
        double x = startX, y = startY;
        int newton = plane.Add(x, y, "Newton");
        plane.Path("Newton trail", [(x, y)], state: "path");
        double gdX = startX, gdY = startY;
        int descent = plane.Add(gdX, gdY, "gradient descent");
        plane.Path("descent trail", [(gdX, gdY)], state: "visited");
        var (gx, gy) = Gradient(s, x, y);
        chart.Add("Newton", 0, SlopeDigits(gx, gy));
        chart.Add("gradient descent", 0, SlopeDigits(gx, gy));
        bool newtonRunning = gx * gx + gy * gy >= limit;
        bool descentRunning = newtonRunning;

        for (int step = 1; step <= maxSteps; step++)
        {
            if (!newtonRunning && !descentRunning)
            {
                break;
            }
            t.Set("step", step);
            if (newtonRunning)
            {
                plane.Probe(newton);
                (gx, gy) = Gradient(s, x, y);
                var (hxx, hxy, hyy) = Hessian(s, x, y);
                Show(table, 0, gx, gy);
                Show(table, 1, hxx, hxy);
                Show(table, 2, hxy, hyy);
                t.Set("Hessian", Shape(hxx, hxy, hyy));
                // Damping: shift H by a multiple of the identity until it is a bowl.
                double shift = 0.0;
                if (damped)
                {
                    while (!(hxx + shift > 0 && (hxx + shift) * (hyy + shift) - hxy * hxy > 0))
                    {
                        shift = shift == 0.0 ? 1.0 : 2.0 * shift;
                    }
                    t.Set("shift", shift);
                }
                double a = hxx + shift;
                double d = hyy + shift;
                double det = a * d - hxy * hxy;
                if (det == 0.0)
                {
                    t.Note("The Hessian is singular: H·d = −g has no single solution");
                    newtonRunning = false;
                }
                else
                {
                    // Solve H·d = −g by Cramer's rule.
                    double dx = -(d * gx - hxy * gy) / det;
                    double dy = -(a * gy - hxy * gx) / det;
                    Show(table, 3, dx, dy);
                    double alpha = 1.0;
                    if (damped)
                    {
                        // Halve the step until f goes down.
                        double here = Value(s, x, y);
                        int halvings = 0;
                        while (Value(s, x + alpha * dx, y + alpha * dy) > here && halvings < MaxHalvings)
                        {
                            alpha = alpha / 2.0;
                            halvings++;
                        }
                        t.Set("step length", alpha);
                    }
                    double nx = Clamp(x + alpha * dx, plane.XMin, plane.XMax);
                    double ny = Clamp(y + alpha * dy, plane.YMin, plane.YMax);
                    plane.Path("Newton step", [(x, y), (nx, ny)], state: "frontier");
                    x = nx;
                    y = ny;
                    plane.Move(newton, x, y);
                    plane.Extend("Newton trail", x, y);
                    (gx, gy) = Gradient(s, x, y);
                    chart.Add("Newton", step, SlopeDigits(gx, gy));
                    if (gx * gx + gy * gy < limit)
                    {
                        newtonRunning = false;
                        plane.Path("Newton step", []);
                        var (cxx, cxy, cyy) = Hessian(s, x, y);
                        t.Set("Hessian", Shape(cxx, cxy, cyy));
                        plane.Mark(newton, cxx * cyy - cxy * cxy > 0 && cxx > 0 ? "done" : "rejected");
                        t.Set("Newton stopped after", step);
                    }
                }
            }
            if (descentRunning)
            {
                (gx, gy) = Gradient(s, gdX, gdY);
                gdX = Clamp(gdX - rate * gx, plane.XMin, plane.XMax);
                gdY = Clamp(gdY - rate * gy, plane.YMin, plane.YMax);
                plane.Move(descent, gdX, gdY);
                plane.Extend("descent trail", gdX, gdY);
                (gx, gy) = Gradient(s, gdX, gdY);
                chart.Add("gradient descent", step, SlopeDigits(gx, gy));
                if (gx * gx + gy * gy < limit)
                {
                    descentRunning = false;
                    plane.Mark(descent, "done");
                    t.Set("gradient descent stopped after", step);
                }
            }
        }

        if (newtonRunning || descentRunning)
        {
            t.Note($"Reached the steps limit, {maxSteps}");
        }
        return (x, y);
    }

    public static void Run(JsonElement input, Tracer t)
    {
        JsonElement given = input.GetProperty("surface");
        var s = new Surface(given[0].GetDouble(), given[1].GetDouble(), given[2].GetDouble(), given[3].GetDouble());
        TracedPlane plane = t.Plane("landscape", input.GetProperty("plane"));
        plane.SetField(41, 41, (x, y) => Fmath.Log(1.0 + Value(s, x, y)));
        t.Legend("path", "Newton's method");
        t.Legend("visited", "Gradient descent");
        t.Legend("frontier", "Newton step");
        t.Legend("done", "Minimum");
        t.Legend("rejected", "Not a minimum");
        t.Note("The colours show log(1 + f), so that the floor of a deep valley stands out");
        TracedGrid table = t.Table("Newton", ["gradient g", "Hessian row 1", "Hessian row 2", "step d"], ["x", "y"]);
        TracedPlot chart = t.Plot("slope", ["gradient descent", "Newton"], "step", "log₁₀ of the slope");
        JsonElement start = input.GetProperty("start");
        Race(plane, table, chart, t, s, start[0].GetDouble(), start[1].GetDouble(), input.GetProperty("damped").GetBoolean(),
            input.GetProperty("rate").GetDouble(), input.GetProperty("tolerance").GetDouble(),
            input.GetProperty("max_steps").GetInt32());
    }
}
