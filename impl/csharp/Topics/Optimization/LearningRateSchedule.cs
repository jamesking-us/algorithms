// Warm-up and learning-rate schedules: the same optimiser and the same peak rate, with the rate changed over time.
//
// Gradient descent with momentum walks down a valley whose walls are steep where the walk starts and gentle
// near the bottom. Every slope it measures has noise added, as a slope measured on a small batch of data has.
// Each schedule is run from the same start with the same noise: constant, warm-up (the rate climbs from zero),
// warm-up then cosine decay (it then falls back to zero), and step decay (it is cut at fixed steps).
using System.Text.Json;
using Algoviz;

namespace Topics.Optimization;

public static class LearningRateSchedule
{
    /// <summary>With dx and dy measured from (Cx, Cy), f = A·dx² + B·dy² + Q·dy⁴: a long valley along x whose
    /// walls (the dy⁴ term) get steeper the further out you are.</summary>
    public readonly record struct Surface(double Cx, double Cy, double A, double B, double Q)
    {
        public static Surface From(JsonElement spec) => new(spec[0].GetDouble(), spec[1].GetDouble(),
            spec[2].GetDouble(), spec[3].GetDouble(), spec[4].GetDouble());

        /// <summary>The function to minimise. Lower is better.</summary>
        public double Value(double x, double y)
        {
            double dx = x - Cx;
            double dy = y - Cy;
            return A * dx * dx + B * dy * dy + Q * dy * dy * dy * dy;
        }

        /// <summary>The slope at a position: how fast the value rises along x and along y.</summary>
        public (double X, double Y) Gradient(double x, double y)
        {
            double dx = x - Cx;
            double dy = y - Cy;
            return (2.0 * A * dx, 2.0 * B * dy + 4.0 * Q * dy * dy * dy);
        }
    }

    /// <summary>The trail of each schedule is drawn in the colour its line has on the charts.</summary>
    private static readonly string[] TrailColours = ["tree", "active", "done", "pivot"];

    /// <summary>The learning rate a schedule gives at a step (steps are numbered from 1).</summary>
    public static double RateAt(string schedule, int step, int steps, double peak, int warmup)
    {
        if (schedule == "constant")
        {
            return peak;
        }
        if (schedule == "step decay")
        {
            // Cut to 30% at one third of the run and again at two thirds.
            if (3 * step > 2 * steps)
            {
                return peak * 0.09;
            }
            if (3 * step > steps)
            {
                return peak * 0.3;
            }
            return peak;
        }
        if (step <= warmup)
        {
            return peak * step / warmup; // climbing in equal steps to the peak
        }
        if (schedule == "warm-up")
        {
            return peak;
        }
        // "warm-up + cosine": half a cosine wave from the peak down to zero at the last step.
        double progress = (double)(step - warmup) / (steps - warmup);
        return peak * 0.5 * (1.0 + Fmath.Cos(Fmath.Pi * progress));
    }

    /// <summary>Whether a step's rate goes on the chart: the first and last steps, both ends of every flat stretch,
    /// a peak, and every <paramref name="every"/>-th step of a slope. That is enough to draw each schedule's true
    /// shape.</summary>
    public static bool IsDrawn(string schedule, int step, int steps, double peak, int warmup, int every)
    {
        if (step == 1 || step == steps)
        {
            return true;
        }
        double here = RateAt(schedule, step, steps, peak, warmup);
        double before = RateAt(schedule, step - 1, steps, peak, warmup);
        double after = RateAt(schedule, step + 1, steps, peak, warmup);
        if (here == before && here == after)
        {
            return false;
        }
        if (here == before || here == after)
        {
            return true;
        }
        if (here > before && here > after)
        {
            return true;
        }
        return step % every == 0;
    }

    private static double Clamp(double value, double low, double high) =>
        value < low ? low : value > high ? high : value;

    /// <summary>One run of gradient descent with momentum.</summary>
    public sealed class Walker(double x, double y, double momentum)
    {
        public double X { get; private set; } = x;
        public double Y { get; private set; } = y;
        private double _vx;
        private double _vy;

        public void Step(double gx, double gy, double rate, TracedPlane plane)
        {
            _vx = momentum * _vx - rate * gx;
            _vy = momentum * _vy - rate * gy;
            // A step that would leave the map stops at its edge.
            X = Clamp(X + _vx, plane.XMin, plane.XMax);
            Y = Clamp(Y + _vy, plane.YMin, plane.YMax);
        }
    }

    /// <summary>A value in thousandths, rounded, so that small values can be read.</summary>
    public static int PerMille(double x) => (int)(x * 1000.0 + 0.5);

    public static void Run(JsonElement input, Tracer t)
    {
        Surface surface = Surface.From(input.GetProperty("surface"));
        List<string> schedules = input.GetProperty("schedules").EnumerateArray().Select(name => name.GetString()!).ToList();
        int steps = input.GetProperty("steps").GetInt32();
        double peak = input.GetProperty("peak").GetDouble();
        int warmup = input.GetProperty("warmup").GetInt32();
        int every = input.GetProperty("every").GetInt32();
        double noiseSize = input.GetProperty("noise").GetDouble();
        var prng = new Prng(input.GetProperty("seed").GetUInt64());
        // The same noise for every schedule: one pair of numbers per step.
        var noise = new (double X, double Y)[steps];
        for (int n = 0; n < steps; n++)
        {
            double nx = prng.NextGaussian();
            double ny = prng.NextGaussian();
            noise[n] = (noiseSize * nx, noiseSize * ny);
        }

        TracedPlane plane = t.Plane("valley", input.GetProperty("plane"));
        plane.SetField(33, 33, surface.Value);
        TracedPlot rates = t.Plot("rate", schedules, "step", "learning rate");
        t.Set("peak rate", peak);
        // What each schedule will do to the rate, drawn in full before any walk starts.
        foreach (string name in schedules)
        {
            for (int step = 1; step <= steps; step++)
            {
                if (IsDrawn(name, step, steps, peak, warmup, every))
                {
                    rates.Add(name, step, RateAt(name, step, steps, peak, warmup));
                }
            }
        }
        TracedPlot chart = t.Plot("value", schedules, "step", "value");

        int count = schedules.Count;
        double startX = input.GetProperty("start")[0].GetDouble();
        double startY = input.GetProperty("start")[1].GetDouble();
        var walkers = new List<Walker>();
        var points = new List<int>();
        for (int k = 0; k < count; k++)
        {
            var walker = new Walker(startX, startY, input.GetProperty("momentum").GetDouble());
            int point = plane.Add(walker.X, walker.Y, schedules[k]);
            plane.Group(point, k);
            plane.Path(schedules[k], [(walker.X, walker.Y)], false, TrailColours[k % 4]);
            chart.Add(schedules[k], 0, surface.Value(walker.X, walker.Y));
            walkers.Add(walker);
            points.Add(point);
        }

        int tail = steps >= 5 ? steps / 5 : 1; // the last fifth of the run, where a good schedule has settled
        double[] tailTotal = new double[count];
        double[] worst = new double[count]; // the highest value each run reaches after the start
        for (int step = 1; step <= steps; step++)
        {
            bool shown = step % every == 0 || step == steps;
            if (shown)
            {
                t.Set("step", step);
            }
            for (int k = 0; k < count; k++)
            {
                Walker walker = walkers[k];
                double rate = RateAt(schedules[k], step, steps, peak, warmup);
                (double gx, double gy) = surface.Gradient(walker.X, walker.Y);
                walker.Step(gx + noise[step - 1].X, gy + noise[step - 1].Y, rate, plane);
                double height = surface.Value(walker.X, walker.Y);
                if (height > worst[k])
                {
                    worst[k] = height;
                }
                if (step > steps - tail)
                {
                    tailTotal[k] += height;
                }
                if (shown)
                {
                    plane.Move(points[k], walker.X, walker.Y);
                    plane.Extend(schedules[k], walker.X, walker.Y);
                    chart.Add(schedules[k], step, height);
                }
            }
        }

        double startHeight = surface.Value(startX, startY);
        for (int k = 0; k < count; k++)
        {
            t.Set(schedules[k] + ": highest value x 1000", PerMille(worst[k]));
            t.Set(schedules[k] + ": mean value at the end x 1000", PerMille(tailTotal[k] / tail));
        }
        // A run is "thrown" if it ever climbs to more than twice the value it started at.
        var threw = new List<string>();
        var kept = new List<string>();
        bool explained = true; // whether every thrown run started at the peak rate and every other run started below it
        for (int k = 0; k < count; k++)
        {
            bool atPeak = RateAt(schedules[k], 1, steps, peak, warmup) == peak;
            if (worst[k] > 2.0 * startHeight)
            {
                threw.Add(schedules[k]);
                explained = explained && atPeak;
            }
            else
            {
                kept.Add(schedules[k]);
                explained = explained && !atPeak;
            }
        }
        if (threw.Count > 0 && kept.Count > 0 && explained)
        {
            t.Note($"Starting at the peak rate, the first steps overshoot the steep walls ({string.Join(", ", threw)}); starting small, they do not ({string.Join(", ", kept)})");
        }
        else if (threw.Count > 0 && kept.Count > 0)
        {
            t.Note($"Thrown to more than twice the starting value: {string.Join(", ", threw)}. Not thrown: {string.Join(", ", kept)}");
        }
        else if (threw.Count > 0)
        {
            t.Note("Every run here is thrown to more than twice its starting value");
        }
        else
        {
            t.Note("No run is thrown above twice its starting value");
        }
        int best = 0;
        for (int k = 0; k < count; k++)
        {
            if (tailTotal[k] < tailTotal[best])
            {
                best = k;
            }
        }
        if (count > 1)
        {
            t.Note($"Over the last {tail} steps, {schedules[best]} stays lowest: {PerMille(tailTotal[best] / tail)} thousandths on average");
        }
    }
}
