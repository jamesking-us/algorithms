// t-SNE: lay out high-dimensional points on a plane so that each point keeps roughly the same near neighbours.
//
// First, for every pair of points, an affinity p_ij says how strongly they are neighbours in the original
// space: a bell curve around each point, its width chosen so that every point has about `perplexity`
// effective neighbours. Then the points start at random on the plane, where the affinity q_ij is measured
// with a heavy-tailed curve, 1 / (1 + distance^2). Gradient descent moves the points to make q match p:
// pairs with p > q attract, pairs with p < q repel. The heavy tail lets far-apart clusters drift well apart.
using System.Text.Json;
using Algoviz;

namespace Topics.MachineLearning;

public static class TSne
{
    public static double[][] SquaredDistances(double[][] data)
    {
        int n = data.Length;
        double[][] result = new double[n][];
        for (int i = 0; i < n; i++)
        {
            result[i] = new double[n];
            for (int j = 0; j < n; j++)
            {
                double total = 0.0;
                for (int d = 0; d < data[i].Length; d++)
                {
                    double diff = data[i][d] - data[j][d];
                    total += diff * diff;
                }
                result[i][j] = total;
            }
        }
        return result;
    }

    /// <summary>p_j|i proportional to exp(-beta * d_ij^2), and the entropy of that distribution in nats.
    /// Distances are counted from the nearest neighbour's. That changes no probability, but the nearest term is
    /// exp(0) = 1, so the sum cannot underflow to 0 however narrow the bell.</summary>
    public static (double[] Row, double Entropy) ConditionalRow(double[] distances, int i, double beta)
    {
        double nearest = -1.0;
        for (int j = 0; j < distances.Length; j++)
        {
            if (j != i && (nearest < 0.0 || distances[j] < nearest))
            {
                nearest = distances[j];
            }
        }
        double[] row = new double[distances.Length];
        double total = 0.0;
        for (int j = 0; j < distances.Length; j++)
        {
            double value = j == i ? 0.0 : Fmath.Exp(-beta * (distances[j] - nearest));
            row[j] = value;
            total += value;
        }
        if (total == 0.0)
        {
            return (row, 0.0); // a point with no neighbours at all
        }
        double weighted = 0.0;
        for (int j = 0; j < distances.Length; j++)
        {
            row[j] = row[j] / total;
            weighted += (distances[j] - nearest) * row[j];
        }
        return (row, Fmath.Log(total) + beta * weighted);
    }

    /// <summary>Find, by bisection, the width (as beta = 1 / 2 sigma^2) that gives point i the wanted perplexity.</summary>
    public static double[] Calibrate(double[] distances, int i, double perplexity)
    {
        double target = Fmath.Log(perplexity); // perplexity 2^H in bits is e^H in nats
        double beta = 1.0;
        double low = 0.0;
        double high = -1.0; // no upper bound found yet
        var (row, entropy) = ConditionalRow(distances, i, beta);
        for (int attempt = 0; attempt < 50; attempt++)
        {
            if (entropy - target < 1e-5 && target - entropy < 1e-5)
            {
                break;
            }
            if (entropy > target)
            {
                low = beta; // too many neighbours: narrow the bell
                beta = high < 0.0 ? beta * 2.0 : (beta + high) / 2.0;
            }
            else
            {
                high = beta; // too few: widen it
                beta = (beta + low) / 2.0;
            }
            (row, entropy) = ConditionalRow(distances, i, beta);
        }
        return row;
    }

    /// <summary>The symmetric affinities p_ij = (p_j|i + p_i|j) / 2n, which sum to 1 over all pairs.</summary>
    public static double[][] Affinities(double[][] data, double perplexity, TracedGrid table)
    {
        int n = data.Length;
        double[][] distances = SquaredDistances(data);
        double[][] conditional = Enumerable.Range(0, n).Select(i => Calibrate(distances[i], i, perplexity)).ToArray();
        double[][] p = new double[n][];
        for (int i = 0; i < n; i++)
        {
            p[i] = new double[n];
            for (int j = 0; j < n; j++)
            {
                p[i][j] = (conditional[i][j] + conditional[j][i]) / (2.0 * n);
                table.SetReal(i, j, p[i][j]);
            }
        }
        return p;
    }

    /// <summary>The unnormalised 1 / (1 + d^2) for every pair on the plane, and their sum.</summary>
    public static (double[][] Kernel, double Total) LowAffinities(TracedPlane plane, List<int> points)
    {
        int n = points.Count;
        double[][] kernel = new double[n][];
        double total = 0.0;
        for (int i = 0; i < n; i++)
        {
            kernel[i] = new double[n];
            for (int j = 0; j < n; j++)
            {
                if (i != j)
                {
                    double dx = plane.X(points[i]) - plane.X(points[j]);
                    double dy = plane.Y(points[i]) - plane.Y(points[j]);
                    kernel[i][j] = 1.0 / (1.0 + dx * dx + dy * dy);
                    total += kernel[i][j];
                }
            }
        }
        return (kernel, total);
    }

    /// <summary>KL(P || Q) = sum of p_ij * log(p_ij / q_ij): what the layout loses about the neighbourhoods.</summary>
    public static double Divergence(double[][] p, double[][] kernel, double total)
    {
        double result = 0.0;
        for (int i = 0; i < p.Length; i++)
        {
            for (int j = 0; j < p.Length; j++)
            {
                if (i != j && p[i][j] > 0.0)
                {
                    result += p[i][j] * Fmath.Log(p[i][j] * total / kernel[i][j]);
                }
            }
        }
        return result;
    }

    /// <summary>One step of gradient descent with momentum. Returns the divergence before the step.</summary>
    public static double Step(double[][] p, TracedPlane plane, List<int> points, double[][] velocity, double rate,
        double momentum, double exaggeration)
    {
        int n = points.Count;
        var (kernel, total) = LowAffinities(plane, points);
        double loss = Divergence(p, kernel, total);
        var gradients = new (double X, double Y)[n];
        for (int i = 0; i < n; i++)
        {
            double gx = 0.0;
            double gy = 0.0;
            for (int j = 0; j < n; j++)
            {
                if (i != j)
                {
                    // 4 (p_ij - q_ij) / (1 + d^2) along y_i - y_j: positive pulls i towards j.
                    double strength = 4.0 * (exaggeration * p[i][j] - kernel[i][j] / total) * kernel[i][j];
                    gx += strength * (plane.X(points[i]) - plane.X(points[j]));
                    gy += strength * (plane.Y(points[i]) - plane.Y(points[j]));
                }
            }
            gradients[i] = (gx, gy);
        }
        for (int i = 0; i < n; i++)
        {
            velocity[i][0] = momentum * velocity[i][0] - rate * gradients[i].X;
            velocity[i][1] = momentum * velocity[i][1] - rate * gradients[i].Y;
            plane.Move(points[i], plane.X(points[i]) + velocity[i][0], plane.Y(points[i]) + velocity[i][1]);
        }
        return loss;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        double[][] data = input.GetProperty("data").EnumerateArray()
            .Select(row => row.EnumerateArray().Select(v => v.GetDouble()).ToArray()).ToArray();
        List<string> names = input.GetProperty("names").EnumerateArray().Select(name => name.GetString()!).ToList();
        int n = data.Length;
        TracedGrid table = t.Table("affinity", names, names);
        double[][] p = Affinities(data, input.GetProperty("perplexity").GetDouble(), table);

        TracedPlane plane = t.Plane("layout", input.GetProperty("plane"));
        var prng = new Prng(input.GetProperty("seed").GetUInt64());
        var points = new List<int>();
        for (int i = 0; i < n; i++)
        {
            double x = prng.NextGaussian() * 0.1;
            double y = prng.NextGaussian() * 0.1;
            int point = plane.Add(x, y, names[i]);
            plane.Group(point, input.GetProperty("groups")[i].GetInt32());
            points.Add(point);
        }
        TracedPlot chart = t.Plot("divergence", ["KL divergence"], "iteration", "KL(P || Q)");

        double[][] velocity = Enumerable.Range(0, n).Select(_ => new double[2]).ToArray();
        int iterations = input.GetProperty("iterations").GetInt32();
        int every = input.GetProperty("every").GetInt32();
        int early = input.GetProperty("early").GetInt32();
        double rate = input.GetProperty("rate").GetDouble();
        double momentum = input.GetProperty("momentum").GetDouble();
        double exaggerated = input.GetProperty("exaggeration").GetDouble();
        t.Set("exaggeration", exaggerated);
        t.Pause(); // the layout is redrawn only every few iterations
        for (int k = 1; k <= iterations; k++)
        {
            double exaggeration = k <= early ? exaggerated : 1.0;
            if (k == early + 1)
            {
                t.Resume();
                t.Set("exaggeration", 1.0);
                t.Note("Early exaggeration ends: the affinities p are no longer multiplied");
                t.Pause();
            }
            double loss = Step(p, plane, points, velocity, rate, momentum, exaggeration);
            if (k % every == 0 || k == iterations)
            {
                t.Resume();
                t.Set("iteration", k);
                for (int i = 0; i < n; i++)
                {
                    plane.Move(points[i], plane.X(points[i]), plane.Y(points[i]));
                }
                chart.Add("KL divergence", k, loss);
                t.Pause();
            }
        }
        t.Resume();
    }
}
