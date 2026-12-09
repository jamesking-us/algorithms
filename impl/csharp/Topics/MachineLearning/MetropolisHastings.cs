// Metropolis-Hastings: draw samples from a distribution known only up to a constant, by a random walk that accepts or rejects each step.
//
// From the current point x, propose a point x' a random step away. If the target density is higher there,
// move. If it is lower, move only with probability density(x') / density(x), and otherwise stay at x and count
// x again. The constant that would make the density integrate to 1 cancels in that ratio, so it is never
// needed. In the long run the walk spends time in each region in proportion to the density there, so a
// histogram of the points it visits takes the target's shape.
using System.Text.Json;
using Algoviz;

namespace Topics.MachineLearning;

public static class MetropolisHastings
{
    /// <summary>The target, up to a constant: a sum of bell curves, each given as [centre, width, height].</summary>
    public static double Density(double[][] bumps, double x)
    {
        double total = 0.0;
        foreach (double[] bump in bumps)
        {
            double d = (x - bump[0]) / bump[1];
            total += bump[2] * Fmath.Exp(-0.5 * d * d);
        }
        return total;
    }

    /// <summary>The histogram bar that x falls in, or -1 if it is off the chart.</summary>
    private static int BinOf(TracedPlane plane, int bins, double x)
    {
        if (x < plane.XMin || x >= plane.XMax)
        {
            return -1;
        }
        return Math.Min((int)((x - plane.XMin) / (plane.XMax - plane.XMin) * bins), bins - 1);
    }

    /// <summary>Run the chain for <paramref name="steps"/> steps. The first <paramref name="shown"/> are drawn one by one, then a summary every <paramref name="every"/> steps.</summary>
    public static void Sample(double[][] bumps, TracedPlane plane, TracedArray histogram, TracedPlot chart, Tracer t,
        double start, double stepSize, int steps, int shown, int every, Prng prng)
    {
        int bins = histogram.Length;
        int[] counts = new int[bins];
        double x = start;
        double p = Density(bumps, x);
        int current = plane.Add(x, p, "x", "diamond");
        int proposal = plane.Add(x, p, "proposal");
        bool flagged = false; // whether the proposal is drawn as rejected
        int accepted = 0;
        for (int k = 1; k <= steps; k++)
        {
            // Propose: a random step from a bell curve centred on x, as likely in one direction as the other.
            double candidate = x + prng.NextGaussian() * stepSize;
            double q = Density(bumps, candidate);
            if (flagged)
            {
                plane.Mark(proposal, "idle");
                flagged = false;
            }
            plane.Move(proposal, candidate, q);
            // Accept if q >= p, and otherwise with probability q / p: written u * p < q, it needs no division.
            double u = prng.NextDouble();
            if (u * p < q)
            {
                x = candidate;
                p = q;
                accepted++;
                plane.Move(current, x, p);
            }
            else
            {
                plane.Mark(proposal, "rejected");
                flagged = true;
            }
            // Either way the chain is now at x, and x is counted once more.
            int b = BinOf(plane, bins, x);
            if (b >= 0)
            {
                counts[b]++;
                if (k <= shown)
                {
                    histogram.Set(b, counts[b]);
                }
            }
            if (k == shown)
            {
                plane.Remove(proposal);
                t.Note("From here on the chain runs unseen; the histogram is redrawn every few steps");
            }
            if (k >= shown && (k % every == 0 || k == shown || k == steps))
            {
                t.Resume();
                for (int i = 0; i < bins; i++)
                {
                    if (histogram.Peek(i) != counts[i])
                    {
                        histogram.Set(i, counts[i]);
                    }
                }
                if (k > shown)
                {
                    plane.Move(current, x, p);
                }
                t.Set("step", k);
                t.Set("accepted %", accepted * 100 / k);
                chart.Add("acceptance", k, (double)accepted / k);
            }
            if (k >= shown)
            {
                t.Pause(); // the chain goes on, but its steps are no longer recorded
            }
        }
        t.Resume();
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("rejected", "Rejected proposal");
        TracedPlane plane = t.Plane("target", input.GetProperty("plane"));
        double[][] bumps = input.GetProperty("bumps").EnumerateArray()
            .Select(bump => bump.EnumerateArray().Select(v => v.GetDouble()).ToArray()).ToArray();
        // Draw the target density as a curve.
        var curve = new List<(double X, double Y)>();
        for (int i = 0; i < 61; i++)
        {
            double x = plane.XMin + (plane.XMax - plane.XMin) * i / 60;
            curve.Add((x, Density(bumps, x)));
        }
        plane.Path("density", curve);
        TracedArray histogram = t.Array("histogram", new int[input.GetProperty("bins").GetInt32()]);
        TracedPlot chart = t.Plot("acceptance", ["acceptance"], "step", "fraction accepted");
        Sample(bumps, plane, histogram, chart, t, input.GetProperty("start").GetDouble(), input.GetProperty("step_size").GetDouble(),
            input.GetProperty("steps").GetInt32(), input.GetProperty("shown").GetInt32(), input.GetProperty("every").GetInt32(),
            new Prng(input.GetProperty("seed").GetUInt64()));
    }
}
