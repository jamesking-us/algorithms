// Simulated annealing: a random walk that always accepts a rise and, while it is hot, often accepts a drop.
using System.Text.Json;
using Algoviz;

namespace Topics.Optimization;

public static class SimulatedAnnealing
{
    public readonly record struct Hill(double Cx, double Cy, double Tall, double Wide);

    /// <summary>The landscape: a sum of smooth hills. This is what the walker tries to raise.</summary>
    public static double Height(IReadOnlyList<Hill> hills, double x, double y)
    {
        double total = 0.0;
        foreach (Hill hill in hills)
        {
            double dx = x - hill.Cx;
            double dy = y - hill.Cy;
            total += hill.Tall * Fmath.Exp(-(dx * dx + dy * dy) / (2.0 * hill.Wide * hill.Wide));
        }
        return total;
    }

    /// <summary>Walk for <paramref name="steps"/> proposals, cooling after each one. Return the highest position visited.</summary>
    public static (double X, double Y) Anneal(TracedPlane plane, TracedPlot chart, Tracer t, IReadOnlyList<Hill> hills,
        (double X, double Y) start, double spread, double temperature, double cooling, int steps, Prng prng)
    {
        (double x, double y) = start;
        double here = Height(hills, x, y);
        int walker = plane.Add(x, y, label: "walker");
        plane.Probe(walker);
        plane.Path("trail", [(x, y)]);
        double bestX = x;
        double bestY = y;
        double bestHeight = here;
        t.Set("best height", bestHeight);
        chart.Add("height", 0, here);
        chart.Add("heat", 0, temperature);
        int drops = 0;

        for (int step = 1; step <= steps; step++)
        {
            // Propose a random position near the walker, kept on the map.
            double newX = Math.Min(Math.Max(x + prng.NextGaussian() * spread, plane.XMin), plane.XMax);
            double newY = Math.Min(Math.Max(y + prng.NextGaussian() * spread, plane.YMin), plane.YMax);
            int proposal = plane.Add(newX, newY, label: "proposal");
            plane.Probe(proposal);
            double there = Height(hills, newX, newY);

            // A rise is always accepted. A drop is accepted with a probability that shrinks
            // as the drop gets deeper and as the temperature falls.
            bool accepted = there >= here;
            if (!accepted && prng.NextDouble() < Fmath.Exp(-(here - there) / temperature))
            {
                accepted = true;
                drops++;
                t.Set("drops accepted", drops);
            }
            if (accepted)
            {
                x = newX;
                y = newY;
                here = there;
                plane.Move(walker, x, y);
                plane.Extend("trail", x, y);
            }
            else
            {
                plane.Mark(proposal, "rejected");
            }
            plane.Remove(proposal);

            if (here > bestHeight)
            {
                bestX = x;
                bestY = y;
                bestHeight = here;
                t.Set("best height", bestHeight);
            }
            temperature = temperature * cooling;
            chart.Add("height", step, here);
            chart.Add("heat", step, temperature);
        }

        // The answer is the best position seen, which need not be where the walker stopped.
        if (here < bestHeight)
        {
            t.Note("Return to the best position seen");
            plane.Move(walker, bestX, bestY);
        }
        plane.Mark(walker, "path");
        return (bestX, bestY);
    }

    public static void Run(JsonElement input, Tracer t)
    {
        List<Hill> hills = input.GetProperty("hills").EnumerateArray()
            .Select(h => new Hill(h[0].GetDouble(), h[1].GetDouble(), h[2].GetDouble(), h[3].GetDouble()))
            .ToList();
        TracedPlane plane = t.Plane("landscape", input.GetProperty("plane"));
        plane.SetField(33, 33, (x, y) => Height(hills, x, y), relief: true);
        TracedPlot chart = t.Plot("progress", ["height", "heat"], "step");
        JsonElement start = input.GetProperty("start");
        Anneal(plane, chart, t, hills, (start[0].GetDouble(), start[1].GetDouble()),
            input.GetProperty("spread").GetDouble(), input.GetProperty("temperature").GetDouble(),
            input.GetProperty("cooling").GetDouble(), input.GetProperty("steps").GetInt32(),
            new Prng(input.GetProperty("seed").GetUInt64()));
    }
}
