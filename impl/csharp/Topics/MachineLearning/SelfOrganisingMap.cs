// Self-organising map: a chain of units on the plane, each pulled towards the samples it wins and dragging its neighbours along.
//
// The units are numbered along the chain. For each sample, the unit closest to it (the winner, or best
// matching unit) moves part of the way towards it, and so do the units near the winner along the chain,
// by less the further along they are. The neighbourhood and the step size both shrink as training goes on:
// first the chain as a whole unfolds over the data, then each unit settles on its own patch.
using System.Text.Json;
using Algoviz;

namespace Topics.MachineLearning;

public static class SelfOrganisingMap
{
    /// <summary>The index of the unit closest to the sample; the earliest one if several are equally close.</summary>
    public static int Winner(TracedPlane plane, List<int> units, int sample)
    {
        int best = 0;
        double bestDistance = 0.0;
        for (int u = 0; u < units.Count; u++)
        {
            double dx = plane.X(units[u]) - plane.X(sample);
            double dy = plane.Y(units[u]) - plane.Y(sample);
            double distance = dx * dx + dy * dy; // squared: the order is the same and no square root is needed
            if (u == 0 || distance < bestDistance)
            {
                best = u;
                bestDistance = distance;
            }
        }
        return best;
    }

    private static List<(double X, double Y)> Chain(TracedPlane plane, List<int> units) =>
        units.Select(unit => (plane.X(unit), plane.Y(unit))).ToList();

    /// <summary>Present <paramref name="steps"/> random samples. Rate and neighbourhood width go from their first value to their second.</summary>
    public static void Train(TracedPlane plane, Tracer t, List<int> units, List<int> samples, int steps,
        double[] rate, double[] width, Prng prng)
    {
        int reach = -1;
        for (int step = 0; step < steps; step++)
        {
            double progress = (double)step / steps;
            double learningRate = rate[0] + (rate[1] - rate[0]) * progress;
            double sigma = width[0] + (width[1] - width[0]) * progress;
            // Units more than two widths along the chain from the winner are left alone.
            int limit = 0;
            while ((limit + 1) * (limit + 1) <= 4.0 * sigma * sigma && limit + 1 < units.Count)
            {
                limit++;
            }
            if (limit != reach)
            {
                reach = limit;
                t.Set("neighbourhood", reach);
            }

            int sample = samples[prng.NextInt(samples.Count)];
            int best = Winner(plane, units, sample);
            plane.Pair(sample, units[best]);
            for (int u = Math.Max(0, best - reach); u < Math.Min(units.Count, best + reach + 1); u++)
            {
                int d = u - best;
                double pull = learningRate * Fmath.Exp(-(d * d) / (2.0 * sigma * sigma));
                double x = plane.X(units[u]);
                double y = plane.Y(units[u]);
                plane.Move(units[u], x + pull * (plane.X(sample) - x), y + pull * (plane.Y(sample) - y));
            }
            plane.Path("chain", Chain(plane, units));
        }
    }

    public static void Run(JsonElement input, Tracer t)
    {
        TracedPlane plane = t.Plane("data", input.GetProperty("plane"));
        var samples = new List<int>();
        foreach (JsonElement sample in input.GetProperty("samples").EnumerateArray())
        {
            samples.Add(plane.Add(sample[0].GetDouble(), sample[1].GetDouble()));
        }
        var prng = new Prng(input.GetProperty("seed").GetUInt64());

        // The units start in a small random cluster in the middle of the plane.
        double centreX = (plane.XMin + plane.XMax) / 2.0;
        double centreY = (plane.YMin + plane.YMax) / 2.0;
        double spread = (plane.XMax - plane.XMin) / 10.0;
        var units = new List<int>();
        int count = input.GetProperty("units").GetInt32();
        for (int u = 0; u < count; u++)
        {
            double x = centreX + (prng.NextDouble() - 0.5) * spread;
            double y = centreY + (prng.NextDouble() - 0.5) * spread;
            int unit = plane.Add(x, y, (u + 1).ToString(), "diamond");
            plane.Group(unit, 0);
            units.Add(unit);
        }
        plane.Path("chain", Chain(plane, units));
        double[] rate = input.GetProperty("rate").EnumerateArray().Select(v => v.GetDouble()).ToArray();
        double[] width = input.GetProperty("width").EnumerateArray().Select(v => v.GetDouble()).ToArray();
        Train(plane, t, units, samples, input.GetProperty("steps").GetInt32(), rate, width, prng);
    }
}
