// Nelder-Mead: move a triangle downhill by reflecting, expanding, contracting and shrinking it, using values alone.
using System.Text.Json;
using Algoviz;

namespace Topics.Optimization;

public static class NelderMead
{
    /// <summary>
    /// With dx and dy measured from (Cx, Cy), f = a·dx² + b·dy² + c·dx·dy + bend·(y − x²)². The first
    /// three terms make a tilted bowl; the last bends its floor into a curved valley along y = x².
    /// </summary>
    public readonly record struct Surface(double Cx, double Cy, double A, double B, double C, double Bend);

    private const double Reflect = 1.0; // the reflected point is as far beyond the centroid as the worst corner is before it
    private const double Expand = 2.0; // an expansion goes twice as far
    private const double Contract = 0.5; // a contraction goes half as far
    private const double Shrink = 0.5; // a shrink halves every corner's distance to the best one

    /// <summary>The function to minimise. Lower is better.</summary>
    public static double Value(Surface s, double x, double y)
    {
        double dx = x - s.Cx;
        double dy = y - s.Cy;
        double ridge = y - x * x;
        return s.A * dx * dx + s.B * dy * dy + s.C * dx * dy + s.Bend * ridge * ridge;
    }

    /// <summary>The corners from best (lowest value) to worst. Of equal values the earlier corner ranks higher.</summary>
    public static int[] Ranking(double[] values)
    {
        int[] order = [0, 1, 2];
        for (int i = 1; i < 3; i++)
        {
            for (int k = i; k > 0 && values[order[k]] < values[order[k - 1]]; k--)
            {
                (order[k], order[k - 1]) = (order[k - 1], order[k]);
            }
        }
        return order;
    }

    private static (double X, double Y)[] Triangle(double[] xs, double[] ys) => [(xs[0], ys[0]), (xs[1], ys[1]), (xs[2], ys[2])];

    /// <summary>Improve the triangle until its corners' values differ by less than the tolerance. Return the best corner.</summary>
    public static (double X, double Y) Minimise(TracedPlane plane, TracedPlot chart, Tracer t, Surface surface,
        double[][] start, double tolerance, int maxIterations)
    {
        double[] xs = new double[3];
        double[] ys = new double[3];
        double[] values = new double[3];
        int[] corners = new int[3];
        for (int k = 0; k < 3; k++)
        {
            xs[k] = start[k][0];
            ys[k] = start[k][1];
            corners[k] = plane.Add(xs[k], ys[k], label: "ABC"[k].ToString());
            plane.Probe(corners[k]);
            values[k] = Value(surface, xs[k], ys[k]);
        }
        plane.Path("simplex", Triangle(xs, ys), closed: true);
        string[] roles = ["idle", "idle", "idle"];
        int evaluations = 3;

        for (int iteration = 0; iteration <= maxIterations; iteration++)
        {
            int[] rank = Ranking(values);
            int best = rank[0];
            int middle = rank[1];
            int worst = rank[2];
            // Colour the best and the worst corner, changing only the marks that are out of date.
            foreach ((int corner, string role) in new[] { (best, "done"), (middle, "idle"), (worst, "active") })
            {
                if (roles[corner] != role)
                {
                    roles[corner] = role;
                    plane.Mark(corners[corner], role);
                }
            }
            chart.Add("best value", iteration, values[best]);
            if (values[worst] - values[best] < tolerance)
            {
                t.Note("The corners' values agree to within the tolerance: the triangle has closed in on a minimum");
                break;
            }
            if (iteration == maxIterations)
            {
                t.Note($"Reached the iterations limit, {maxIterations}");
                break;
            }
            t.Set("iteration", iteration + 1);

            // Everything happens on the line from the worst corner through the centroid of the other two.
            double ox = (xs[best] + xs[middle]) / 2.0;
            double oy = (ys[best] + ys[middle]) / 2.0;
            double rx = ox + Reflect * (ox - xs[worst]);
            double ry = oy + Reflect * (oy - ys[worst]);
            int reflected = plane.Add(rx, ry, label: "reflect", shape: "diamond");
            plane.Probe(reflected);
            double reflectedValue = Value(surface, rx, ry);
            evaluations++;
            List<int> trials = [reflected];
            double newX = rx;
            double newY = ry;
            double newValue = reflectedValue;
            string move = "reflect";

            if (reflectedValue < values[best])
            {
                // Better than every corner: this direction is good, so try going twice as far.
                double ex = ox + Expand * (rx - ox);
                double ey = oy + Expand * (ry - oy);
                int expanded = plane.Add(ex, ey, label: "expand", shape: "diamond");
                plane.Probe(expanded);
                double expandedValue = Value(surface, ex, ey);
                evaluations++;
                trials.Add(expanded);
                if (expandedValue < reflectedValue)
                {
                    plane.Mark(reflected, "rejected");
                    newX = ex;
                    newY = ey;
                    newValue = expandedValue;
                    move = "expand";
                }
                else
                {
                    plane.Mark(expanded, "rejected");
                }
            }
            else if (reflectedValue >= values[middle])
            {
                // No better than the middle corner: the step was too long. Try a point between.
                double cx;
                double cy;
                double toBeat;
                if (reflectedValue < values[worst])
                {
                    cx = ox + Contract * (rx - ox); // outside: halfway out towards the reflected point
                    cy = oy + Contract * (ry - oy);
                    toBeat = reflectedValue;
                }
                else
                {
                    cx = ox + Contract * (xs[worst] - ox); // inside: halfway back towards the worst corner
                    cy = oy + Contract * (ys[worst] - oy);
                    toBeat = values[worst];
                }
                int contracted = plane.Add(cx, cy, label: "contract", shape: "diamond");
                plane.Probe(contracted);
                double contractedValue = Value(surface, cx, cy);
                evaluations++;
                trials.Add(contracted);
                plane.Mark(reflected, "rejected");
                if (contractedValue < toBeat)
                {
                    newX = cx;
                    newY = cy;
                    newValue = contractedValue;
                    move = "contract";
                }
                else
                {
                    plane.Mark(contracted, "rejected");
                    move = "shrink";
                }
            }

            t.Set("move", move);
            if (move == "shrink")
            {
                // Nothing on the line helps: pull both other corners halfway towards the best one.
                plane.RemoveAll(trials);
                foreach (int k in new[] { middle, worst })
                {
                    xs[k] = xs[best] + Shrink * (xs[k] - xs[best]);
                    ys[k] = ys[best] + Shrink * (ys[k] - ys[best]);
                    plane.Move(corners[k], xs[k], ys[k]);
                    plane.Probe(corners[k]);
                    values[k] = Value(surface, xs[k], ys[k]);
                    evaluations++;
                }
            }
            else
            {
                // The worst corner jumps to the accepted point.
                xs[worst] = newX;
                ys[worst] = newY;
                values[worst] = newValue;
                plane.Move(corners[worst], newX, newY);
                plane.RemoveAll(trials);
            }
            plane.Path("simplex", Triangle(xs, ys), closed: true);
            t.Set("evaluations", evaluations);
        }

        int bestCorner = Ranking(values)[0];
        plane.Mark(corners[bestCorner], "path");
        return (xs[bestCorner], ys[bestCorner]);
    }

    public static void Run(JsonElement input, Tracer t)
    {
        JsonElement shape = input.GetProperty("surface");
        var surface = new Surface(shape[0].GetDouble(), shape[1].GetDouble(), shape[2].GetDouble(),
            shape[3].GetDouble(), shape[4].GetDouble(), shape[5].GetDouble());
        TracedPlane plane = t.Plane("landscape", input.GetProperty("plane"));
        plane.SetField(41, 41, (x, y) => Value(surface, x, y));
        t.Legend("done", "Best corner");
        t.Legend("active", "Worst corner");
        t.Note("Lower is better. The method sees only values at points, never a slope");
        TracedPlot chart = t.Plot("progress", ["best value"], "iteration", "value");
        double[][] start = input.GetProperty("start").EnumerateArray()
            .Select(p => new[] { p[0].GetDouble(), p[1].GetDouble() }).ToArray();
        Minimise(plane, chart, t, surface, start, input.GetProperty("tolerance").GetDouble(),
            input.GetProperty("max_iterations").GetInt32());
    }
}
