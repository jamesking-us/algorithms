// The (1+1) evolution strategy: one parent, one mutated child per generation, and the better survives.
//
// The child is the parent plus Gaussian noise of standard deviation sigma, the step size. The
// step size adapts by the one-fifth success rule: after a success it grows by a factor `grow`,
// after a failure it shrinks by grow^(1/4). It settles where about one child in five succeeds:
// long steps while the way ahead is easy, short ones near the minimum.
using System.Text.Json;
using Algoviz;

namespace Topics.Optimization;

public static class EvolutionStrategy
{
    private const double Ln10 = 2.302585092994046;
    private const int Ring = 24; // corners of the polygon drawn for the circle of radius sigma

    /// <summary>
    /// With dx = x − cx, f = dx² + stretch·(y − cy − bend·dx²)²: a round bowl when stretch is 1 and
    /// bend 0, a long valley bent into a parabola otherwise. Its minimum is 0, at (cx, cy).
    /// </summary>
    public readonly record struct Surface(double Cx, double Cy, double Stretch, double Bend);

    /// <summary>The function to minimise. Lower is better.</summary>
    public static double Value(Surface s, double x, double y)
    {
        double dx = x - s.Cx;
        double r = y - s.Cy - s.Bend * dx * dx;
        return dx * dx + s.Stretch * r * r;
    }

    private static double Log10(double v) => Fmath.Log(Math.Max(v, 1e-30)) / Ln10;

    /// <summary>Draw the circle of radius sigma round the parent: most children land within it.</summary>
    private static void ShowReach(TracedPlane plane, List<(double C, double S)> ring, double x, double y, double sigma) =>
        plane.Path("step size", ring.Select(p => (x + sigma * p.C, y + sigma * p.S)).ToList(), closed: true,
            state: "frontier");

    /// <summary>Run the strategy for a number of generations. Returns the final parent.</summary>
    public static (double X, double Y) Evolve(TracedPlane plane, TracedPlot chart, Tracer t, Surface s, double startX,
        double startY, double sigma, double grow, int generations, Prng prng)
    {
        double shrink = Fmath.Exp(-Fmath.Log(grow) / 4.0); // grow^(-1/4): four failures undo one success
        var ring = new List<(double C, double S)>();
        for (int k = 0; k < Ring; k++)
        {
            ring.Add((Fmath.Cos(2.0 * Fmath.Pi * k / Ring), Fmath.Sin(2.0 * Fmath.Pi * k / Ring)));
        }
        double x = startX, y = startY;
        double here = Value(s, x, y);
        int parent = plane.Add(x, y, "parent");
        plane.Path("trail", [(x, y)], state: "path");
        ShowReach(plane, ring, x, y, sigma);
        chart.Add("value", 0, Log10(here));
        chart.Add("step size", 0, Log10(sigma));
        int successes = 0;

        for (int generation = 1; generation <= generations; generation++)
        {
            double cx = x + sigma * prng.NextGaussian();
            double cy = y + sigma * prng.NextGaussian();
            int child = plane.Add(cx, cy, "child");
            plane.Probe(child);
            double there = Value(s, cx, cy);
            if (there <= here)
            {
                // The child is at least as good: it replaces the parent, and the steps grow.
                (x, y, here) = (cx, cy, there);
                plane.Move(parent, x, y);
                plane.Extend("trail", x, y);
                successes++;
                t.Set("successes", successes);
                sigma = sigma * grow;
            }
            else
            {
                // The parent survives, and the steps shrink.
                plane.Mark(child, "rejected");
                sigma = sigma * shrink;
            }
            plane.Remove(child);
            t.Set("sigma", sigma);
            ShowReach(plane, ring, x, y, sigma);
            chart.Add("value", generation, Log10(here));
            chart.Add("step size", generation, Log10(sigma));
        }

        plane.Mark(parent, "done");
        t.Set("success rate", generations > 0 ? (double)successes / generations : 0.0);
        return (x, y);
    }

    public static void Run(JsonElement input, Tracer t)
    {
        JsonElement given = input.GetProperty("surface");
        var s = new Surface(given[0].GetDouble(), given[1].GetDouble(), given[2].GetDouble(), given[3].GetDouble());
        TracedPlane plane = t.Plane("landscape", input.GetProperty("plane"));
        plane.SetField(41, 41, (x, y) => Fmath.Log(1.0 + Value(s, x, y)));
        t.Legend("path", "Parent's trail");
        t.Legend("frontier", "Circle of radius sigma");
        t.Legend("rejected", "Worse child");
        t.Legend("done", "Final parent");
        t.Note("The colours show log(1 + f), lower is better");
        TracedPlot chart = t.Plot("progress", ["value", "step size"], "generation", "log₁₀");
        JsonElement start = input.GetProperty("start");
        Evolve(plane, chart, t, s, start[0].GetDouble(), start[1].GetDouble(), input.GetProperty("sigma").GetDouble(),
            input.GetProperty("grow").GetDouble(), input.GetProperty("generations").GetInt32(),
            new Prng(input.GetProperty("seed").GetUInt64()));
    }
}
