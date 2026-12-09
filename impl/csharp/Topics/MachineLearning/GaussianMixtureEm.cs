// Gaussian mixture by expectation-maximisation: share each point among bell curves, then refit each curve to its share.
using System.Text.Json;
using Algoviz;

namespace Topics.MachineLearning;

public static class GaussianMixtureEm
{
    // The colour of group k on the plane is the colour of state Colours[k], so a curve can match its points.
    private static readonly string[] Colours = ["tree", "active", "done", "pivot"];
    private const int Samples = 51;

    private static readonly double LogTwoPi = Fmath.Log(2.0 * Fmath.Pi);

    /// <summary>A weighted sum of one-dimensional normal distributions.</summary>
    public sealed class Mixture(List<double> means, List<double> variances, List<double> weights)
    {
        public List<double> Means { get; } = means;
        public List<double> Variances { get; } = variances;
        public List<double> Weights { get; } = weights;
        public int Count => Means.Count;

        /// <summary>log(weight_k · N(x | mean_k, variance_k)): the log of component k's share of the density at x.</summary>
        public double LogPart(int k, double x)
        {
            double gap = x - Means[k];
            return Fmath.Log(Weights[k]) - 0.5 * LogTwoPi - 0.5 * Fmath.Log(Variances[k]) - gap * gap / (2.0 * Variances[k]);
        }

        public double Part(int k, double x) => Fmath.Exp(LogPart(k, x));
    }

    /// <summary>Component k's weighted density, sampled across the plane. With k = -1, the whole mixture.</summary>
    private static List<(double X, double Y)> Curve(TracedPlane plane, Mixture mixture, int k)
    {
        var line = new List<(double X, double Y)>();
        for (int s = 0; s < Samples; s++)
        {
            double x = plane.XMin + (plane.XMax - plane.XMin) * s / (Samples - 1);
            double y = 0.0;
            if (k >= 0)
            {
                y = mixture.Part(k, x);
            }
            else
            {
                for (int j = 0; j < mixture.Count; j++)
                {
                    y += mixture.Part(j, x);
                }
            }
            line.Add((x, y));
        }
        return line;
    }

    /// <summary>E step: each component's responsibility for each point, and the log-likelihood of the data.</summary>
    /// <remarks>
    /// The responsibility of component k for point i is its share of the density at x_i. The
    /// shares are worked out from logarithms, shifted by the largest, so that none underflows.
    /// </remarks>
    public static (double[,] Resp, double LogLikelihood) Expectation(List<double> xs, Mixture mixture, TracedGrid shares)
    {
        int count = mixture.Count;
        var resp = new double[count, xs.Count];
        double logLikelihood = 0.0;
        for (int i = 0; i < xs.Count; i++)
        {
            var logs = new double[count];
            for (int k = 0; k < count; k++)
            {
                logs[k] = mixture.LogPart(k, xs[i]);
            }
            double top = logs.Max();
            double total = 0.0;
            for (int k = 0; k < count; k++)
            {
                resp[k, i] = Fmath.Exp(logs[k] - top);
                total += resp[k, i];
            }
            for (int k = 0; k < count; k++)
            {
                resp[k, i] /= total;
                shares.SetReal(k, i, resp[k, i]);
            }
            logLikelihood += top + Fmath.Log(total);
        }
        return (resp, logLikelihood);
    }

    /// <summary>M step: refit every component to the points, each point counted by the component's responsibility for it.</summary>
    public static void Maximisation(List<double> xs, double[,] resp, Mixture mixture, double floor)
    {
        for (int k = 0; k < mixture.Count; k++)
        {
            double amount = 0.0;
            double weightedSum = 0.0;
            for (int i = 0; i < xs.Count; i++)
            {
                amount += resp[k, i];
                weightedSum += resp[k, i] * xs[i];
            }
            if (amount < 1e-12)
            {
                continue; // a component that explains nothing keeps its old parameters
            }
            double mean = weightedSum / amount;
            double spread = 0.0;
            for (int i = 0; i < xs.Count; i++)
            {
                double gap = xs[i] - mean;
                spread += resp[k, i] * gap * gap;
            }
            mixture.Means[k] = mean;
            // A component that shrinks onto one point would have zero variance and infinite density.
            mixture.Variances[k] = Math.Max(spread / amount, floor);
            mixture.Weights[k] = amount / xs.Count;
        }
    }

    /// <summary>Alternate the two steps until the log-likelihood stops rising. Return the last log-likelihood.</summary>
    /// <remarks>
    /// The first <paramref name="detailed"/> iterations show every responsibility; after that only the curves and
    /// the parameters are shown, and the responsibilities once more at the end.
    /// </remarks>
    public static double Em(TracedPlane plane, TracedGrid shares, TracedGrid parameters, TracedPlot chart, Tracer t,
        List<int> points, Mixture mixture, double floor, int iterations, double tolerance, int detailed)
    {
        List<double> xs = points.Select(p => plane.X(p)).ToList();
        int count = mixture.Count;
        var centres = new List<int>();
        for (int k = 0; k < count; k++)
        {
            plane.Path("component " + (k + 1), Curve(plane, mixture, k), state: Colours[k]);
            centres.Add(plane.Add(mixture.Means[k], mixture.Part(k, mixture.Means[k]), "mean " + (k + 1), "diamond"));
            plane.Group(centres[k], k);
        }
        plane.Path("mixture", Curve(plane, mixture, -1), state: "frontier");
        int[] owner = new int[xs.Count];
        Array.Fill(owner, -1);
        double previous = 0.0;
        double logLikelihood = 0.0;
        double[,] resp = new double[0, 0];
        bool skipped = false;
        for (int iteration = 1; iteration <= iterations; iteration++)
        {
            t.Set("iteration", iteration);
            if (iteration == detailed + 1)
            {
                t.Note("Skipping ahead: from here on the responsibilities are worked out without being shown");
            }
            if (iteration > detailed)
            {
                skipped = true;
                t.Pause();
            }
            (resp, logLikelihood) = Expectation(xs, mixture, shares);
            t.Resume();
            // Colour each point by the component most responsible for it.
            for (int i = 0; i < xs.Count; i++)
            {
                int best = 0;
                for (int k = 1; k < count; k++)
                {
                    if (resp[k, i] > resp[best, i])
                    {
                        best = k;
                    }
                }
                if (best != owner[i])
                {
                    owner[i] = best;
                    plane.Group(points[i], best);
                }
            }
            chart.Add("log-likelihood", iteration - 1, logLikelihood);
            if (iteration > 1 && logLikelihood - previous < tolerance)
            {
                t.Note("The log-likelihood rose by less than the tolerance: converged");
                break;
            }
            previous = logLikelihood;

            Maximisation(xs, resp, mixture, floor);
            for (int k = 0; k < count; k++)
            {
                parameters.SetReal(0, k, mixture.Means[k]);
                parameters.SetReal(1, k, mixture.Variances[k]);
                parameters.SetReal(2, k, mixture.Weights[k]);
                plane.Path("component " + (k + 1), Curve(plane, mixture, k), state: Colours[k]);
                plane.Move(centres[k], mixture.Means[k], mixture.Part(k, mixture.Means[k]));
            }
            plane.Path("mixture", Curve(plane, mixture, -1), state: "frontier");
        }
        if (skipped)
        {
            for (int i = 0; i < xs.Count; i++)
            {
                for (int k = 0; k < count; k++)
                {
                    shares.SetReal(k, i, resp[k, i]);
                }
            }
        }
        return logLikelihood;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        List<double> means = input.GetProperty("means").EnumerateArray().Select(m => m.GetDouble()).ToList();
        int count = means.Count;
        for (int k = 0; k < count; k++)
        {
            t.Legend(Colours[k], "Component " + (k + 1));
        }
        t.Legend("frontier", "Mixture");
        TracedPlane plane = t.Plane("data", input.GetProperty("plane"));
        var points = new List<int>();
        foreach (JsonElement x in input.GetProperty("points").EnumerateArray())
        {
            points.Add(plane.Add(x.GetDouble(), 0.0));
        }
        List<string> names = Enumerable.Range(1, count).Select(k => k.ToString()).ToList();
        TracedGrid shares = t.Table("responsibility", names, Enumerable.Range(1, points.Count).Select(i => i.ToString()).ToList());
        TracedGrid parameters = t.Table("parameters", ["mean", "variance", "weight"], names);
        double variance = input.GetProperty("variance").GetDouble();
        var mixture = new Mixture(means, Enumerable.Repeat(variance, count).ToList(),
            Enumerable.Repeat(1.0 / count, count).ToList());
        for (int k = 0; k < count; k++)
        {
            parameters.SetReal(0, k, mixture.Means[k]);
            parameters.SetReal(1, k, mixture.Variances[k]);
            parameters.SetReal(2, k, mixture.Weights[k]);
        }
        TracedPlot chart = t.Plot("likelihood", ["log-likelihood"], "iteration", "log-likelihood");
        Em(plane, shares, parameters, chart, t, points, mixture, input.GetProperty("min_variance").GetDouble(),
            input.GetProperty("iterations").GetInt32(), input.GetProperty("tolerance").GetDouble(),
            input.GetProperty("detailed").GetInt32());
    }
}
