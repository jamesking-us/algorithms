// Backtracking line search: halve a trial step until it lowers the function by enough (the Armijo condition),
// then take it.
using System.Text.Json;
using Algoviz;

namespace Topics.Optimization;

public static class BacktrackingLineSearch
{
    /// <summary>
    /// With dx and dy measured from (Cx, Cy), f = a·dx² + b·dy² + c·dx·dy + bend·(y − x²)²: a tilted bowl
    /// whose floor the last term bends.
    /// </summary>
    public readonly record struct Surface(double Cx, double Cy, double A, double B, double C, double Bend);

    private const int Samples = 32; // points on the drawn slice
    private const int MaxHalvings = 30;

    /// <summary>The function to minimise. Lower is better.</summary>
    public static double Value(Surface s, double x, double y)
    {
        double dx = x - s.Cx;
        double dy = y - s.Cy;
        double ridge = y - x * x;
        return s.A * dx * dx + s.B * dy * dy + s.C * dx * dy + s.Bend * ridge * ridge;
    }

    /// <summary>The slope along x and along y.</summary>
    public static (double X, double Y) Gradient(Surface s, double x, double y)
    {
        double dx = x - s.Cx;
        double dy = y - s.Cy;
        double ridge = y - x * x;
        return (2.0 * s.A * dx + s.C * dy - 4.0 * s.Bend * x * ridge, 2.0 * s.B * dy + s.C * dx + 2.0 * s.Bend * ridge);
    }

    private static double Clamp(double v, double low, double high) => Math.Min(Math.Max(v, low), high);

    /// <summary>
    /// Gradient descent whose every step length is found by backtracking. Return where it stops.
    /// The slice shows the function along the downhill direction, rescaled so that the first trial step is 1
    /// wide and the drop the slope predicts for it is 1 deep: the tangent line always runs from (0, 0) to
    /// (1, −1), and the Armijo line from (0, 0) to (1, −sufficient).
    /// </summary>
    public static (double X, double Y) Descend(TracedPlane landscape, TracedPlane slice, TracedPlot chart, Tracer t,
        Surface surface, (double X, double Y) start, double firstStep, double sufficient, double tolerance, int maxSteps)
    {
        (double x, double y) = start;
        int walker = landscape.Add(x, y, label: "x");
        landscape.Path("trail", [(x, y)], state: "path");
        double here = Value(surface, x, y);
        chart.Add("value", 0, here);
        double limit = tolerance * tolerance; // compare squared slopes, so no square root is needed
        List<int> trials = [];
        int evaluations = 0;

        for (int step = 1; step <= maxSteps; step++)
        {
            landscape.Probe(walker);
            (double gx, double gy) = Gradient(surface, x, y);
            double slope2 = gx * gx + gy * gy; // the slope along the downhill direction is −slope2
            if (slope2 < limit)
            {
                t.Note("The slope is below the tolerance: stop");
                return (x, y);
            }
            t.Set("step", step);
            slice.RemoveAll(trials);
            trials = [];
            double scale = firstStep * slope2; // the drop the tangent predicts for the first trial step
            var curve = new List<(double X, double Y)>();
            for (int k = 0; k <= Samples; k++)
            {
                double share = (double)k / Samples;
                double along = Value(surface, x - firstStep * share * gx, y - firstStep * share * gy);
                curve.Add((share, Clamp((along - here) / scale, slice.YMin, slice.YMax)));
            }
            slice.Path("f along the step", curve);

            double alpha = firstStep;
            int halvings = 0;
            int trial = landscape.Add(x, y, label: "trial", shape: "diamond");
            double tx;
            double ty;
            double there;
            while (true)
            {
                tx = x - alpha * gx;
                ty = y - alpha * gy;
                landscape.Move(trial, Clamp(tx, landscape.XMin, landscape.XMax), Clamp(ty, landscape.YMin, landscape.YMax));
                there = Value(surface, tx, ty);
                evaluations++;
                int point = slice.Add(alpha / firstStep, Clamp((there - here) / scale, slice.YMin, slice.YMax),
                    shape: "diamond");
                slice.Probe(point);
                trials.Add(point);
                // Armijo: the step must achieve at least a fixed share of the drop the slope promises.
                if (there <= here - sufficient * alpha * slope2)
                {
                    slice.Mark(point, "done");
                    break;
                }
                slice.Mark(point, "rejected");
                if (halvings == MaxHalvings)
                {
                    t.Note("The step has shrunk to nothing without enough decrease: stop");
                    landscape.Remove(trial);
                    return (x, y);
                }
                alpha = alpha / 2.0;
                halvings++;
            }
            t.Set("halvings", halvings);
            t.Set("step size", alpha);
            t.Set("evaluations", evaluations);
            landscape.Remove(trial);
            x = tx;
            y = ty;
            here = there;
            landscape.Move(walker, x, y);
            landscape.Extend("trail", x, y);
            chart.Add("value", step, here);
        }

        t.Note($"Reached the steps limit, {maxSteps}");
        return (x, y);
    }

    public static void Run(JsonElement input, Tracer t)
    {
        JsonElement shape = input.GetProperty("surface");
        var surface = new Surface(shape[0].GetDouble(), shape[1].GetDouble(), shape[2].GetDouble(),
            shape[3].GetDouble(), shape[4].GetDouble(), shape[5].GetDouble());
        TracedPlane landscape = t.Plane("landscape", input.GetProperty("plane"));
        landscape.SetField(41, 41, (x, y) => Value(surface, x, y));
        TracedPlane slice = t.Plane("slice", input.GetProperty("slice"));
        double sufficient = input.GetProperty("sufficient").GetDouble();
        slice.Path("tangent", [(0.0, 0.0), (1.0, -1.0)]);
        slice.Path("Armijo line", [(0.0, 0.0), (1.0, -sufficient)], state: "frontier");
        t.Legend("frontier", "Armijo line");
        t.Legend("done", "Accepted step");
        t.Note("Lower is better. Each step goes downhill; the slice below shows the function along that direction");
        TracedPlot chart = t.Plot("value", ["value"], "step", "value");
        JsonElement start = input.GetProperty("start");
        Descend(landscape, slice, chart, t, surface, (start[0].GetDouble(), start[1].GetDouble()),
            input.GetProperty("first_step").GetDouble(), sufficient, input.GetProperty("tolerance").GetDouble(),
            input.GetProperty("max_steps").GetInt32());
    }
}
