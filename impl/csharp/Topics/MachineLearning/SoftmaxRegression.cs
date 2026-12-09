// Softmax regression: one linear score per class, turned into probabilities, trained by gradient descent on cross-entropy.
using System.Text.Json;
using Algoviz;

namespace Topics.MachineLearning;

public static class SoftmaxRegression
{
    // The colour of group k on the plane is the colour of state Colours[k], so a region can match its points.
    private static readonly string[] Colours = ["tree", "active", "done", "pivot"];

    /// <summary>Each class's score w_x·x + w_y·y + b at a position. Each row of weights is w_x, w_y, b.</summary>
    public static double[] Scores(double[][] weights, double x, double y) =>
        weights.Select(w => w[0] * x + w[1] * y + w[2]).ToArray();

    /// <summary>The softmax of the scores, shifted by the largest score so that no exponential overflows.</summary>
    public static double[] Probabilities(double[][] weights, double x, double y)
    {
        double[] z = Scores(weights, x, y);
        double top = z.Max();
        double[] p = z.Select(score => Fmath.Exp(score - top)).ToArray();
        double total = 0.0;
        foreach (double value in p)
        {
            total += value;
        }
        return p.Select(value => value / total).ToArray();
    }

    /// <summary>The average of -log(probability given to the right class).</summary>
    public static double CrossEntropy(double[][] weights, List<double> xs, List<double> ys, List<int> labels)
    {
        double total = 0.0;
        for (int i = 0; i < xs.Count; i++)
        {
            double[] z = Scores(weights, xs[i], ys[i]);
            double top = z.Max();
            double spread = 0.0;
            foreach (double score in z)
            {
                spread += Fmath.Exp(score - top);
            }
            // -log softmax, written as log-sum-exp minus the right score, so that it never asks for log(0).
            total += top + Fmath.Log(spread) - z[labels[i]];
        }
        return total / xs.Count;
    }

    /// <summary>The class with the highest score; the earliest of several equal.</summary>
    public static int Predict(double[][] weights, double x, double y)
    {
        double[] z = Scores(weights, x, y);
        int best = 0;
        for (int k = 1; k < z.Length; k++)
        {
            if (z[k] > z[best])
            {
                best = k;
            }
        }
        return best;
    }

    /// <summary>The part of a convex polygon where a·x + b·y + c &gt;= 0 (one step of Sutherland-Hodgman).</summary>
    private static List<(double X, double Y)> Clip(List<(double X, double Y)> polygon, double a, double b, double c)
    {
        var kept = new List<(double X, double Y)>();
        for (int k = 0; k < polygon.Count; k++)
        {
            (double px, double py) = polygon[k];
            (double qx, double qy) = polygon[(k + 1) % polygon.Count];
            double pSide = a * px + b * py + c;
            double qSide = a * qx + b * qy + c;
            if (pSide >= 0.0)
            {
                kept.Add((px, py));
            }
            if ((pSide >= 0.0) != (qSide >= 0.0))
            {
                double share = pSide / (pSide - qSide);
                kept.Add((px + share * (qx - px), py + share * (qy - py)));
            }
        }
        return kept;
    }

    /// <summary>Where class k scores at least as high as every other class: the plane cut by one line per rival.</summary>
    public static List<(double X, double Y)> Region(TracedPlane plane, double[][] weights, int k)
    {
        List<(double X, double Y)> polygon =
            [(plane.XMin, plane.YMin), (plane.XMax, plane.YMin), (plane.XMax, plane.YMax), (plane.XMin, plane.YMax)];
        for (int j = 0; j < weights.Length; j++)
        {
            if (j != k && polygon.Count > 0)
            {
                polygon = Clip(polygon, weights[k][0] - weights[j][0], weights[k][1] - weights[j][1],
                    weights[k][2] - weights[j][2]);
            }
        }
        return polygon.Count >= 3 ? polygon : [];
    }

    /// <summary>Start with every score zero and take one step downhill per epoch. Return the weights, one row per class.</summary>
    public static double[][] Train(TracedPlane plane, TracedGrid table, TracedPlot chart, Tracer t, List<double> xs,
        List<double> ys, List<int> labels, int classes, double rate, int epochs, int every)
    {
        int n = xs.Count;
        double[][] weights = Enumerable.Range(0, classes).Select(_ => new double[3]).ToArray();
        for (int epoch = 1; epoch <= epochs; epoch++)
        {
            chart.Add("loss", epoch - 1, CrossEntropy(weights, xs, ys, labels));
            // The slope for class k: each point pulls by (probability of k) - (1 if k is its class else 0).
            double[][] slopes = Enumerable.Range(0, classes).Select(_ => new double[3]).ToArray();
            for (int i = 0; i < n; i++)
            {
                double[] p = Probabilities(weights, xs[i], ys[i]);
                for (int k = 0; k < classes; k++)
                {
                    double error = p[k] - (labels[i] == k ? 1.0 : 0.0);
                    slopes[k][0] += error * xs[i];
                    slopes[k][1] += error * ys[i];
                    slopes[k][2] += error;
                }
            }
            for (int k = 0; k < classes; k++)
            {
                for (int m = 0; m < 3; m++)
                {
                    weights[k][m] -= rate * slopes[k][m] / n;
                }
            }

            if (epoch % every == 0 || epoch == epochs)
            {
                t.Set("epoch", epoch);
                for (int k = 0; k < classes; k++)
                {
                    for (int m = 0; m < 3; m++)
                    {
                        table.SetReal(k, m, weights[k][m]);
                    }
                    plane.Path("class " + (k + 1), Region(plane, weights, k), closed: true, state: Colours[k]);
                }
                int wrong = 0;
                for (int i = 0; i < n; i++)
                {
                    if (Predict(weights, xs[i], ys[i]) != labels[i])
                    {
                        wrong++;
                    }
                }
                t.Set("mistakes", wrong);
            }
        }
        chart.Add("loss", epochs, CrossEntropy(weights, xs, ys, labels));
        return weights;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        int classes = 0;
        foreach (JsonElement item in input.GetProperty("points").EnumerateArray())
        {
            classes = Math.Max(classes, item[2].GetInt32() + 1);
        }
        for (int k = 0; k < classes; k++)
        {
            t.Legend(Colours[k], "Class " + (k + 1));
        }
        TracedPlane plane = t.Plane("data", input.GetProperty("plane"));
        var xs = new List<double>();
        var ys = new List<double>();
        var labels = new List<int>();
        foreach (JsonElement item in input.GetProperty("points").EnumerateArray())
        {
            int label = item[2].GetInt32();
            int point = plane.Add(item[0].GetDouble(), item[1].GetDouble());
            plane.Group(point, label);
            xs.Add(item[0].GetDouble());
            ys.Add(item[1].GetDouble());
            labels.Add(label);
        }
        TracedGrid table = t.Table("weights", Enumerable.Range(1, classes).Select(k => "class " + k).ToList(),
            ["w_x", "w_y", "b"]);
        TracedPlot chart = t.Plot("loss", ["loss"], "epoch", "cross-entropy");
        Train(plane, table, chart, t, xs, ys, labels, classes, input.GetProperty("learning_rate").GetDouble(),
            input.GetProperty("epochs").GetInt32(), input.GetProperty("every").GetInt32());
    }
}
