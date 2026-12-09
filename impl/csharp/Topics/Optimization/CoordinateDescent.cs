// Coordinate descent: minimise along one axis at a time, raced against gradient descent from the same start.
using System.Text.Json;
using Algoviz;

namespace Topics.Optimization;

public static class CoordinateDescent
{
    /// <summary>
    /// f = a·dx² + b·dy² + c·dx·dy with dx and dy measured from the bowl's lowest point (Cx, Cy). The cross
    /// term c tilts the bowl away from the axes; 4ab &gt; c² keeps it a bowl.
    /// </summary>
    public readonly record struct Bowl(double Cx, double Cy, double A, double B, double C);

    /// <summary>The function to minimise. Lower is better.</summary>
    public static double Value(Bowl bowl, double x, double y)
    {
        double dx = x - bowl.Cx;
        double dy = y - bowl.Cy;
        return bowl.A * dx * dx + bowl.B * dy * dy + bowl.C * dx * dy;
    }

    /// <summary>The slope along x and along y.</summary>
    public static (double X, double Y) Gradient(Bowl bowl, double x, double y)
    {
        double dx = x - bowl.Cx;
        double dy = y - bowl.Cy;
        return (2.0 * bowl.A * dx + bowl.C * dy, 2.0 * bowl.B * dy + bowl.C * dx);
    }

    /// <summary>The lowest point of the bowl along the horizontal line through y: where the slope along x is zero.</summary>
    public static double BestX(Bowl bowl, double y) => bowl.Cx - bowl.C * (y - bowl.Cy) / (2.0 * bowl.A);

    /// <summary>The lowest point along the vertical line through x.</summary>
    public static double BestY(Bowl bowl, double x) => bowl.Cy - bowl.C * (x - bowl.Cx) / (2.0 * bowl.B);

    /// <summary>One step of each method in turn until both have settled or the steps run out.</summary>
    public static void Race(TracedPlane plane, TracedPlot chart, Tracer t, Bowl bowl, (double X, double Y) start,
        double rate, double tolerance, int maxSteps)
    {
        (double cdX, double cdY) = start;
        (double gdX, double gdY) = start;
        int coordinate = plane.Add(cdX, cdY, label: "coordinate");
        plane.Path("coordinate trail", [(cdX, cdY)], state: "tree");
        int gradientWalker = plane.Add(gdX, gdY, label: "gradient");
        plane.Path("gradient trail", [(gdX, gdY)], state: "active");
        chart.Add("coordinate", 0, Value(bowl, cdX, cdY));
        chart.Add("gradient", 0, Value(bowl, gdX, gdY));
        bool cdRunning = true;
        bool gdRunning = true;
        double limit = tolerance * tolerance; // compare squared slopes, so no square root is needed

        for (int step = 1; step <= maxSteps; step++)
        {
            if (!cdRunning && !gdRunning)
            {
                break;
            }
            t.Set("step", step);
            if (cdRunning)
            {
                (double gx, double gy) = Gradient(bowl, cdX, cdY);
                if (gx * gx + gy * gy < limit)
                {
                    cdRunning = false;
                    plane.Mark(coordinate, "done");
                    plane.Path("line", []);
                    t.Set("coordinate settled after", step - 1);
                }
                else
                {
                    // Odd steps search along x, even steps along y; each jumps straight to the lowest point of its line.
                    if (step % 2 == 1)
                    {
                        plane.Path("line", [(plane.XMin, cdY), (plane.XMax, cdY)], state: "frontier");
                        cdX = BestX(bowl, cdY);
                    }
                    else
                    {
                        plane.Path("line", [(cdX, plane.YMin), (cdX, plane.YMax)], state: "frontier");
                        cdY = BestY(bowl, cdX);
                    }
                    plane.Move(coordinate, cdX, cdY);
                    plane.Extend("coordinate trail", cdX, cdY);
                    chart.Add("coordinate", step, Value(bowl, cdX, cdY));
                }
            }
            if (gdRunning)
            {
                (double gx, double gy) = Gradient(bowl, gdX, gdY);
                if (gx * gx + gy * gy < limit)
                {
                    gdRunning = false;
                    plane.Mark(gradientWalker, "done");
                    t.Set("gradient settled after", step - 1);
                }
                else
                {
                    // Both coordinates at once, a fixed share of the slope; the edge of the map stops a step.
                    gdX = Math.Min(Math.Max(gdX - rate * gx, plane.XMin), plane.XMax);
                    gdY = Math.Min(Math.Max(gdY - rate * gy, plane.YMin), plane.YMax);
                    plane.Move(gradientWalker, gdX, gdY);
                    plane.Extend("gradient trail", gdX, gdY);
                    chart.Add("gradient", step, Value(bowl, gdX, gdY));
                }
            }
        }

        if (cdRunning || gdRunning)
        {
            t.Note($"Reached the steps limit, {maxSteps}");
        }
    }

    public static void Run(JsonElement input, Tracer t)
    {
        JsonElement shape = input.GetProperty("bowl");
        var bowl = new Bowl(shape[0].GetDouble(), shape[1].GetDouble(), shape[2].GetDouble(), shape[3].GetDouble(),
            shape[4].GetDouble());
        TracedPlane plane = t.Plane("landscape", input.GetProperty("plane"));
        plane.SetField(41, 41, (x, y) => Value(bowl, x, y));
        t.Legend("frontier", "Line being searched");
        t.Legend("tree", "Coordinate descent");
        t.Legend("active", "Gradient descent");
        t.Note("Lower is better. Coordinate descent changes one coordinate per step; gradient descent changes both");
        TracedPlot chart = t.Plot("value", ["coordinate", "gradient"], "step", "value");
        JsonElement start = input.GetProperty("start");
        Race(plane, chart, t, bowl, (start[0].GetDouble(), start[1].GetDouble()), input.GetProperty("rate").GetDouble(),
            input.GetProperty("tolerance").GetDouble(), input.GetProperty("max_steps").GetInt32());
    }
}
