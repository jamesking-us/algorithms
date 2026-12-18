// Denoising diffusion: destroy a shape with noise a little at a time, then make new samples by undoing it.
//
// Forward, each step shrinks every point slightly and adds Gaussian noise, until the shape is a blob.
// Backward, generation starts from fresh noise and steps back; each step needs the score, the direction in
// which the noised data are more likely. A real model learns the score with a network. Here the data are a
// few known points, so the noised data are exactly a mixture of Gaussians and its score is computed in closed
// form: no network is trained.
using System.Text.Json;
using Algoviz;

namespace Topics.MachineLearning;

public static class DiffusionModel
{
    /// <summary>Newton's method for the square root, written out so every language rounds the same way.</summary>
    public static double SquareRoot(double x)
    {
        if (x <= 0.0)
        {
            return 0.0;
        }
        double guess = x > 1.0 ? x : 1.0;
        for (int k = 0; k < 60; k++)
        {
            guess = 0.5 * (guess + x / guess);
        }
        return guess;
    }

    /// <summary>How much noise each step adds. Beta[t] rises in a straight line; Signal[t] is what is left of
    /// the data: the product of (1 - beta) so far, usually written alpha-bar. Index 0 is the clean data.</summary>
    public sealed class Schedule
    {
        public int Steps { get; }
        public double[] Beta { get; }
        public double[] Signal { get; }

        public Schedule(int steps, double first, double last)
        {
            Steps = steps;
            Beta = new double[steps + 1];
            Signal = new double[steps + 1];
            Signal[0] = 1.0;
            for (int t = 1; t <= steps; t++)
            {
                double b = steps == 1 ? first : first + (last - first) * (t - 1) / (steps - 1);
                Beta[t] = b;
                Signal[t] = Signal[t - 1] * (1.0 - b);
            }
        }
    }

    /// <summary>One forward step: keep sqrt(1 - beta) of the point and add noise of variance beta.</summary>
    public static (double X, double Y) NoiseStep(double x, double y, double beta, Prng prng)
    {
        double keep = SquareRoot(1.0 - beta);
        double spread = SquareRoot(beta);
        double noiseX = prng.NextGaussian();
        double noiseY = prng.NextGaussian();
        return (keep * x + spread * noiseX, keep * y + spread * noiseY);
    }

    /// <summary>The exact score of the noised data at (x, y): the slope of the log of their density.
    /// After noising, data point d is a Gaussian centred on sqrt(signal) * d with variance 1 - signal. The score
    /// of that mixture points from (x, y) towards a weighted average of the centres, nearer ones weighing more.</summary>
    public static (double X, double Y) Score(double x, double y, (double X, double Y)[] data, double signal)
    {
        double scale = SquareRoot(signal);
        double variance = 1.0 - signal;
        double[] exponents = new double[data.Length];
        for (int k = 0; k < data.Length; k++)
        {
            double dx = x - scale * data[k].X;
            double dy = y - scale * data[k].Y;
            exponents[k] = -(dx * dx + dy * dy) / (2.0 * variance);
        }
        double top = exponents[0];
        foreach (double e in exponents)
        {
            top = Math.Max(top, e);
        }
        double total = 0.0;
        double meanX = 0.0;
        double meanY = 0.0;
        for (int k = 0; k < data.Length; k++)
        {
            double weight = Fmath.Exp(exponents[k] - top);
            total += weight;
            meanX += weight * scale * data[k].X;
            meanY += weight * scale * data[k].Y;
        }
        return ((meanX / total - x) / variance, (meanY / total - y) / variance);
    }

    /// <summary>One backward step from level t to t - 1: move along the score, undo the shrinking, add a little
    /// noise back.</summary>
    public static (double X, double Y) DenoiseStep(double x, double y, (double X, double Y)[] data, Schedule schedule,
        int t, Prng prng)
    {
        double beta = schedule.Beta[t];
        (double X, double Y) s = Score(x, y, data, schedule.Signal[t]);
        double grow = SquareRoot(1.0 - beta);
        double meanX = (x + beta * s.X) / grow;
        double meanY = (y + beta * s.Y) / grow;
        if (t == 1)
        {
            return (meanX, meanY); // the last step adds no noise
        }
        double spread = SquareRoot(beta);
        double noiseX = prng.NextGaussian();
        double noiseY = prng.NextGaussian();
        return (meanX + spread * noiseX, meanY + spread * noiseY);
    }

    /// <summary>The mean squared distance from each point to the nearest data point, shrunk as that noise level
    /// shrinks it. At level 0 this is the distance to the data themselves: 0 when every point sits on the shape.</summary>
    public static double DistanceToData((double X, double Y)[] cloud, (double X, double Y)[] data, double signal)
    {
        double scale = SquareRoot(signal);
        double total = 0.0;
        foreach (var p in cloud)
        {
            double best = -1.0;
            foreach (var d in data)
            {
                double dx = p.X - scale * d.X;
                double dy = p.Y - scale * d.Y;
                double square = dx * dx + dy * dy;
                if (best < 0.0 || square < best)
                {
                    best = square;
                }
            }
            total += best;
        }
        return total / cloud.Length;
    }

    private static void Show(TracedPlane plane, List<int> points, (double X, double Y)[] cloud)
    {
        for (int i = 0; i < points.Count; i++)
        {
            plane.Move(points[i], cloud[i].X, cloud[i].Y);
        }
    }

    public static void Run(JsonElement input, Tracer t)
    {
        (double X, double Y)[] data = input.GetProperty("data").EnumerateArray()
            .Select(d => (d[0].GetDouble(), d[1].GetDouble())).ToArray();
        int steps = input.GetProperty("steps").GetInt32();
        int every = input.GetProperty("every").GetInt32();
        var schedule = new Schedule(steps, input.GetProperty("beta_first").GetDouble(), input.GetProperty("beta_last").GetDouble());
        var prng = new Prng(input.GetProperty("seed").GetUInt64());
        t.Legend("target", "Data");
        t.Legend("active", "Sample");

        // Forward: the data themselves are noised, step by step.
        TracedPlane noising = t.Plane("noising", input.GetProperty("plane"));
        TracedPlot chart = t.Plot("distance", ["noising", "sampling"], "noise level", "squared distance to the nearest data point");
        (double X, double Y)[] cloud = [.. data];
        var points = new List<int>();
        foreach (var p in cloud)
        {
            points.Add(noising.Add(p.X, p.Y));
        }
        noising.MarkAll(points, "target");
        t.Set("noise level", 0);
        chart.Add("noising", 0, 0.0);
        for (int level = 1; level <= steps; level++)
        {
            for (int i = 0; i < cloud.Length; i++)
            {
                cloud[i] = NoiseStep(cloud[i].X, cloud[i].Y, schedule.Beta[level], prng);
            }
            if (level % every == 0 || level == steps)
            {
                t.Set("noise level", level);
                t.Set("signal left", schedule.Signal[level]);
                Show(noising, points, cloud);
                chart.Add("noising", level, DistanceToData(cloud, data, schedule.Signal[level]));
            }
        }
        t.Note("The shape is gone: what is left is almost pure noise, whatever the data were");

        // Backward: start from fresh noise and step back with the score of the noised data.
        TracedPlane sampling = t.Plane("sampling", input.GetProperty("plane"));
        var shape = new List<int>();
        foreach (var d in data)
        {
            shape.Add(sampling.Add(d.X, d.Y, null, "diamond"));
        }
        sampling.MarkAll(shape, "target");
        int count = input.GetProperty("samples").GetInt32();
        var drawn = new (double X, double Y)[count];
        for (int i = 0; i < count; i++)
        {
            double x = prng.NextGaussian();
            double y = prng.NextGaussian();
            drawn[i] = (x, y);
        }
        var samples = new List<int>();
        foreach (var p in drawn)
        {
            samples.Add(sampling.Add(p.X, p.Y));
        }
        sampling.MarkAll(samples, "active");
        t.Set("noise level", steps);
        t.Set("signal left", schedule.Signal[steps]);
        chart.Add("sampling", steps, DistanceToData(drawn, data, schedule.Signal[steps]));
        for (int level = steps; level >= 1; level--)
        {
            for (int i = 0; i < drawn.Length; i++)
            {
                drawn[i] = DenoiseStep(drawn[i].X, drawn[i].Y, data, schedule, level, prng);
            }
            if ((level - 1) % every == 0)
            {
                t.Set("noise level", level - 1);
                t.Set("signal left", schedule.Signal[level - 1]);
                Show(sampling, samples, drawn);
                chart.Add("sampling", level - 1, DistanceToData(drawn, data, schedule.Signal[level - 1]));
            }
        }
        double off = DistanceToData(drawn, data, 1.0);
        t.Set("distance to the data", off);
        if (off < 0.01)
        {
            t.Note("Every sample has landed on the shape, at or right beside a data point: the exact score of a small data set can only give that data back");
        }
        else
        {
            t.Note("The steps were too coarse: the samples stop short of the shape, between the data points");
        }
    }
}
