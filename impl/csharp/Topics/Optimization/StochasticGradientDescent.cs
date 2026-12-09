// Stochastic gradient descent: fit a line by stepping on the slope of a few random points at a time, beside
// full-batch descent.
using System.Text.Json;
using Algoviz;

namespace Topics.Optimization;

public static class StochasticGradientDescent
{
    /// <summary>The average squared vertical distance from the points to the line y = w·x + b, over all the data.</summary>
    public static double MeanSquaredError(double[] xs, double[] ys, double w, double b)
    {
        double total = 0.0;
        for (int i = 0; i < xs.Length; i++)
        {
            double residual = (w * xs[i] + b) - ys[i];
            total += residual * residual;
        }
        return total / xs.Length;
    }

    /// <summary>The slope of the mean squared error over the points in <paramref name="batch"/> only: an estimate of the full slope.</summary>
    public static (double W, double B) Gradient(double[] xs, double[] ys, IReadOnlyList<int> batch, double w, double b)
    {
        double sumW = 0.0;
        double sumB = 0.0;
        foreach (int i in batch)
        {
            double residual = (w * xs[i] + b) - ys[i];
            sumW += residual * xs[i];
            sumB += residual;
        }
        return (2.0 * sumW / batch.Count, 2.0 * sumB / batch.Count);
    }

    /// <summary>The two ends of y = w·x + b at the left and right edges of the plane.</summary>
    private static (double X, double Y)[] Line(TracedPlane plane, double w, double b) =>
        [(plane.XMin, w * plane.XMin + b), (plane.XMax, w * plane.XMax + b)];

    /// <summary>Train both fits for <paramref name="epochs"/> passes over the data.</summary>
    public static void Train(TracedPlane plane, TracedPlot chart, Tracer t, double[] xs, double[] ys, double rate,
        double decay, int batchSize, int epochs, Prng prng)
    {
        int n = xs.Length;
        int[] every = Enumerable.Range(0, n).ToArray();
        double w = 0.0; // the minibatch fit
        double b = 0.0;
        double fullW = 0.0; // the full-batch fit
        double fullB = 0.0;
        plane.Path("minibatch fit", Line(plane, w, b), state: "tree");
        plane.Path("full-batch fit", Line(plane, fullW, fullB), state: "active");
        double startError = MeanSquaredError(xs, ys, w, b);
        chart.Add("minibatch", 0, startError);
        chart.Add("full batch", 0, startError);
        int updates = 0;

        for (int epoch = 0; epoch < epochs; epoch++)
        {
            t.Set("epoch", epoch + 1);
            double step = rate / (1.0 + decay * epoch); // the learning rate, shrinking each epoch if decay > 0
            t.Set("rate", step);
            // A fresh random order each epoch; consecutive slices of it are the batches.
            List<int> order = [.. every];
            prng.Shuffle(order);
            for (int first = 0; first < n; first += batchSize)
            {
                List<int> batch = order.GetRange(first, Math.Min(batchSize, n - first));
                plane.MarkAll(batch, "frontier");
                (double slopeW, double slopeB) = Gradient(xs, ys, batch, w, b);
                w -= step * slopeW;
                b -= step * slopeB;
                updates++;
                plane.Path("minibatch fit", Line(plane, w, b), state: "tree");
                chart.Add("minibatch", epoch + (double)(first + batch.Count) / n, MeanSquaredError(xs, ys, w, b));
                plane.MarkAll(batch, "idle");
            }
            t.Set("minibatch updates", updates);

            // Full-batch descent takes one step per pass, on the exact slope.
            (double fullSlopeW, double fullSlopeB) = Gradient(xs, ys, every, fullW, fullB);
            fullW -= step * fullSlopeW;
            fullB -= step * fullSlopeB;
            plane.Path("full-batch fit", Line(plane, fullW, fullB), state: "active");
            chart.Add("full batch", epoch + 1, MeanSquaredError(xs, ys, fullW, fullB));
        }

        t.Set("w", w);
        t.Set("b", b);
    }

    public static void Run(JsonElement input, Tracer t)
    {
        TracedPlane plane = t.Plane("data", input.GetProperty("plane"));
        double[] xs = input.GetProperty("points").EnumerateArray().Select(p => p[0].GetDouble()).ToArray();
        double[] ys = input.GetProperty("points").EnumerateArray().Select(p => p[1].GetDouble()).ToArray();
        for (int i = 0; i < xs.Length; i++)
        {
            plane.Add(xs[i], ys[i]);
        }
        t.Legend("frontier", "In this batch");
        t.Legend("tree", "Minibatch fit");
        t.Legend("active", "Full-batch fit");
        TracedPlot chart = t.Plot("error", ["minibatch", "full batch"], "epoch", "mean squared error");
        Train(plane, chart, t, xs, ys, input.GetProperty("rate").GetDouble(), input.GetProperty("decay").GetDouble(),
            input.GetProperty("batch_size").GetInt32(), input.GetProperty("epochs").GetInt32(),
            new Prng(input.GetProperty("seed").GetUInt64()));
    }
}
