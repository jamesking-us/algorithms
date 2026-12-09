// Gradient descent: walk downhill, each step in proportion to the slope, until the ground is flat.
using System.Text.Json;
using Algoviz;

namespace Topics.Optimization;

public static class GradientDescent
{
    /// <summary>A bowl: its lowest point (Cx, Cy) and how steeply it rises along x (A) and along y (B).</summary>
    public readonly record struct Bowl(double Cx, double Cy, double A, double B);

    /// <summary>The function to minimise: zero at the bowl's centre and rising in every direction. Lower is better.</summary>
    public static double Value(Bowl bowl, double x, double y)
    {
        double dx = x - bowl.Cx;
        double dy = y - bowl.Cy;
        return bowl.A * dx * dx + bowl.B * dy * dy;
    }

    /// <summary>The slope at a position: how fast the value rises along x and along y. It points uphill.</summary>
    public static (double X, double Y) Gradient(Bowl bowl, double x, double y) =>
        (2.0 * bowl.A * (x - bowl.Cx), 2.0 * bowl.B * (y - bowl.Cy));

    /// <summary>Step downhill from the start until the slope is below the tolerance or the steps run out.</summary>
    public static (double X, double Y) Descend(TracedPlane plane, TracedPlot chart, Tracer t, Bowl bowl,
        (double X, double Y) start, double rate, double tolerance, int maxSteps)
    {
        (double x, double y) = start;
        int guess = plane.Add(x, y, label: "guess");
        plane.Path("trail", [(x, y)]);
        chart.Add("value", 0, Value(bowl, x, y));

        for (int step = 1; step <= maxSteps; step++)
        {
            t.Set("step", step);
            plane.Probe(guess);
            (double gx, double gy) = Gradient(bowl, x, y);
            double slope = Math.Sqrt(gx * gx + gy * gy);
            t.Set("slope", slope);
            if (slope < tolerance)
            {
                plane.Mark(guess, "done");
                return (x, y);
            }

            // Step against the gradient: downhill, and further where the ground is steeper.
            x = x - rate * gx;
            y = y - rate * gy;
            // A step that would leave the map stops at its edge.
            x = Math.Min(Math.Max(x, plane.XMin), plane.XMax);
            y = Math.Min(Math.Max(y, plane.YMin), plane.YMax);
            plane.Move(guess, x, y);
            plane.Extend("trail", x, y);
            chart.Add("value", step, Value(bowl, x, y));
        }

        t.Note("Out of steps, and the ground here is still not flat");
        return (x, y);
    }

    public static void Run(JsonElement input, Tracer t)
    {
        JsonElement shape = input.GetProperty("bowl");
        var bowl = new Bowl(shape[0].GetDouble(), shape[1].GetDouble(), shape[2].GetDouble(), shape[3].GetDouble());
        TracedPlane plane = t.Plane("landscape", input.GetProperty("plane"));
        plane.SetField(33, 33, (x, y) => Value(bowl, x, y), relief: true);
        t.Note("On this landscape lower is better: the aim is the bottom of the bowl");
        TracedPlot chart = t.Plot("value", ["value"], "step", "value");
        JsonElement start = input.GetProperty("start");
        Descend(plane, chart, t, bowl, (start[0].GetDouble(), start[1].GetDouble()),
            input.GetProperty("rate").GetDouble(), input.GetProperty("tolerance").GetDouble(),
            input.GetProperty("max_steps").GetInt32());
    }
}
