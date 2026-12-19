// Active learning: let the model choose which points to have labelled, one at a time.
//
// A pool of points starts unlabelled except for one point of each class. Each round a logistic regression is fitted
// to the labelled points and asks for one more label. Uncertainty sampling asks for the unlabelled point the model is
// least sure about: the one nearest its boundary. Random sampling, run alongside on the same pool, asks for any
// unlabelled point. Labels come from the pool's hidden classes: the stand-in for a person answering.
using System.Text.Json;
using Algoviz;

namespace Topics.MachineLearning;

public static class ActiveLearning
{
    /// <summary>The pool: each point's position and its hidden class.</summary>
    public sealed record Pool(List<double> Xs, List<double> Ys, List<int> Labels);

    /// <summary>Points scattered around each cluster's centre, each with its cluster's class.</summary>
    public static Pool MakePool(Prng prng, JsonElement clusters)
    {
        var pool = new Pool([], [], []);
        foreach (JsonElement cluster in clusters.EnumerateArray())
        {
            int count = cluster.GetProperty("count").GetInt32();
            double spread = cluster.GetProperty("spread").GetDouble();
            for (int n = 0; n < count; n++)
            {
                double dx = prng.NextGaussian();
                double dy = prng.NextGaussian();
                pool.Xs.Add(cluster.GetProperty("x").GetDouble() + spread * dx);
                pool.Ys.Add(cluster.GetProperty("y").GetDouble() + spread * dy);
                pool.Labels.Add(cluster.GetProperty("label").GetInt32());
            }
        }
        return pool;
    }

    /// <summary>Logistic regression by gradient descent from zero: [bias, weight on x, weight on y]. A small penalty
    /// on the two weights keeps them finite when the labelled points can be split perfectly.</summary>
    public static double[] Fit(Pool pool, List<int> chosen, int steps, double rate, double penalty)
    {
        double[] w = [0.0, 0.0, 0.0];
        for (int step = 0; step < steps; step++)
        {
            double[] slope = [0.0, 0.0, 0.0];
            foreach (int k in chosen)
            {
                double error = Fmath.Sigmoid(w[0] + w[1] * pool.Xs[k] + w[2] * pool.Ys[k]) - pool.Labels[k];
                slope[0] += error;
                slope[1] += error * pool.Xs[k];
                slope[2] += error * pool.Ys[k];
            }
            w[0] -= rate * slope[0] / chosen.Count;
            w[1] -= rate * (slope[1] / chosen.Count + penalty * w[1]);
            w[2] -= rate * (slope[2] / chosen.Count + penalty * w[2]);
        }
        return w;
    }

    /// <summary>The percentage of the whole pool the model classifies correctly.</summary>
    public static int Accuracy(double[] w, Pool pool)
    {
        int right = 0;
        for (int k = 0; k < pool.Xs.Count; k++)
        {
            if ((w[0] + w[1] * pool.Xs[k] + w[2] * pool.Ys[k] >= 0.0) == (pool.Labels[k] == 1))
            {
                right++;
            }
        }
        return 100 * right / pool.Xs.Count;
    }

    /// <summary>Where the line bias + a·x + b·y = 0 crosses the edges of the plane: the first two crossings
    /// found.</summary>
    public static List<(double X, double Y)> Boundary(double[] w, TracedPlane plane)
    {
        var ends = new List<(double X, double Y)>();
        if (w[2] != 0.0)
        {
            foreach (double x in new[] { plane.XMin, plane.XMax })
            {
                double y = -(w[0] + w[1] * x) / w[2];
                if (plane.YMin <= y && y <= plane.YMax)
                {
                    ends.Add((x, y));
                }
            }
        }
        if (w[1] != 0.0)
        {
            foreach (double y in new[] { plane.YMin, plane.YMax })
            {
                double x = -(w[0] + w[2] * y) / w[1];
                if (plane.XMin < x && x < plane.XMax)
                {
                    ends.Add((x, y));
                }
            }
        }
        return ends.Take(2).ToList();
    }

    /// <summary>The unlabelled point closest to the boundary: the smallest |bias + a·x + b·y| (the first on a
    /// tie).</summary>
    public static int MostUncertain(double[] w, Pool pool, bool[] labelled)
    {
        int best = -1;
        double bestMargin = 0.0;
        for (int k = 0; k < pool.Xs.Count; k++)
        {
            if (labelled[k])
            {
                continue;
            }
            double margin = w[0] + w[1] * pool.Xs[k] + w[2] * pool.Ys[k];
            margin = margin >= 0.0 ? margin : -margin;
            if (best < 0 || margin < bestMargin)
            {
                best = k;
                bestMargin = margin;
            }
        }
        return best;
    }

    /// <summary>An unlabelled point chosen at random.</summary>
    public static int AnyUnlabelled(Prng prng, bool[] labelled)
    {
        var left = Enumerable.Range(0, labelled.Length).Where(k => !labelled[k]).ToList();
        return left[prng.NextInt(left.Count)];
    }

    public static void Run(JsonElement input, Tracer t)
    {
        var prng = new Prng(input.GetProperty("seed").GetUInt64());
        Pool pool = MakePool(prng, input.GetProperty("clusters"));
        int steps = input.GetProperty("steps").GetInt32();
        double rate = input.GetProperty("rate").GetDouble();
        double penalty = input.GetProperty("penalty").GetDouble();
        int queries = input.GetProperty("queries").GetInt32();
        int size = pool.Xs.Count;
        t.Legend("done", "Asked by uncertainty sampling");
        t.Legend("frontier", "Asked by random sampling");

        TracedPlane plane = t.Plane("pool", input.GetProperty("plane"));
        for (int k = 0; k < size; k++)
        {
            plane.Add(pool.Xs[k], pool.Ys[k]);
        }
        TracedPlot chart = t.Plot("accuracy on the pool", ["uncertainty", "random"], "labels", "accuracy %", yMin: 0, yMax: 100);
        double[] everything = Fit(pool, Enumerable.Range(0, size).ToList(), steps, rate, penalty);
        int best = Accuracy(everything, pool);
        chart.Reference("every label", best);

        // Both strategies start from the same two labels: the first point of each class.
        int[] first = [pool.Labels.IndexOf(0), pool.Labels.IndexOf(1)];
        List<int>[] asked = [[.. first], [.. first]];
        bool[][] labelled = [new bool[size], new bool[size]];
        foreach (int k in first)
        {
            labelled[0][k] = true;
            labelled[1][k] = true;
            plane.Group(k, pool.Labels[k]);
            plane.Mark(k, "done");
        }
        string[] names = ["uncertainty", "random"];
        int[] reached = [0, 0]; // how many labels each strategy needed to come within 2 points of the every-label model
        t.Note("One labelled point of each class to start. Each round both strategies fit a logistic regression and ask for one more label");
        for (int round = 0; round <= queries; round++)
        {
            for (int s = 0; s < 2; s++)
            {
                double[] w = Fit(pool, asked[s], steps, rate, penalty);
                plane.Path($"{names[s]} boundary", Boundary(w, plane), false, s == 0 ? "path" : "frontier");
                int score = Accuracy(w, pool);
                chart.Add(names[s], asked[s].Count, score);
                if (reached[s] == 0 && score >= best - 2)
                {
                    reached[s] = asked[s].Count;
                }
                if (round == queries)
                {
                    continue;
                }
                int k = s == 0 ? MostUncertain(w, pool, labelled[s]) : AnyUnlabelled(prng, labelled[s]);
                labelled[s][k] = true;
                asked[s].Add(k);
                plane.Group(k, pool.Labels[k]);
                if (s == 0 || !labelled[0][k])
                {
                    plane.Mark(k, s == 0 ? "done" : "frontier");
                }
            }
            t.Set("labels", asked[0].Count);
        }

        if (reached[0] > 0 && reached[1] > 0)
        {
            t.Note($"Within 2 points of the model given every label ({best}%): uncertainty sampling after {reached[0]} labels, random sampling after {reached[1]}");
        }
        else if (reached[1] > 0)
        {
            t.Note($"Random sampling comes within 2 points of the model given every label ({best}%) after {reached[1]} labels; uncertainty sampling never does. Asking only near its own boundary, it never learns what it does not know");
        }
        else if (reached[0] > 0)
        {
            t.Note($"Uncertainty sampling comes within 2 points of the model given every label ({best}%) after {reached[0]} labels; random sampling never does");
        }
        else
        {
            t.Note($"Neither strategy comes within 2 points of the model given every label ({best}%) in {asked[0].Count} labels");
        }
    }
}
