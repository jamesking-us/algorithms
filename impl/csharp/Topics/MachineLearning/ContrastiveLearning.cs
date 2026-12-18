// Contrastive learning: pull the two views of each item together and push every other item away.
//
// Every view has an embedding, a point on the unit circle, and the similarity of two views is the dot
// product of their embeddings. For each view the loss is a softmax over all the other views, at a
// temperature, that wants the partner view to win (InfoNCE). Gradient descent moves the points along the
// circle. Here each embedding is its own free parameter; a real system trains a network that produces them.
using System.Text.Json;
using Algoviz;

namespace Topics.MachineLearning;

public static class ContrastiveLearning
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

    /// <summary>The unit vector in the direction of (x, y).</summary>
    public static double[] OntoCircle(double x, double y)
    {
        double length = SquareRoot(x * x + y * y);
        return [x / length, y / length];
    }

    /// <summary>The dot product of two unit vectors: the cosine of the angle between them.</summary>
    public static double Similarity(double[] a, double[] b) => a[0] * b[0] + a[1] * b[1];

    /// <summary>Views 2k and 2k+1 are the two views of item k.</summary>
    public static int Partner(int view) => view % 2 == 0 ? view + 1 : view - 1;

    /// <summary>The softmax over every view but i itself of similarity / temperature: how hard i looks at each.</summary>
    public static double[] Attention(double[][] u, int i, double temperature)
    {
        int n = u.Length;
        double[] scores = new double[n];
        for (int k = 0; k < n; k++)
        {
            scores[k] = Similarity(u[i], u[k]) / temperature;
        }
        double top = scores[Partner(i)];
        for (int k = 0; k < n; k++)
        {
            if (k != i && scores[k] > top)
            {
                top = scores[k];
            }
        }
        double[] weights = new double[n];
        double total = 0.0;
        for (int k = 0; k < n; k++)
        {
            weights[k] = k == i ? 0.0 : Fmath.Exp(scores[k] - top);
        }
        foreach (double w in weights)
        {
            total += w;
        }
        for (int k = 0; k < n; k++)
        {
            weights[k] = weights[k] / total;
        }
        return weights;
    }

    /// <summary>The mean over views of -log(share of the softmax the partner gets); without the push, just
    /// -similarity / T.</summary>
    public static double Loss(double[][] u, double temperature, bool push)
    {
        double total = 0.0;
        for (int i = 0; i < u.Length; i++)
        {
            if (push)
            {
                total -= Fmath.Log(Attention(u, i, temperature)[Partner(i)]);
            }
            else
            {
                total -= Similarity(u[i], u[Partner(i)]) / temperature;
            }
        }
        return total / u.Length;
    }

    /// <summary>The slope of the loss with respect to each embedding.
    /// The loss of view i changes with the similarity s(i, k) at the rate (p(i, k) - [k is i's partner]) / T:
    /// negative for the partner (raise that similarity), positive for everyone else (lower it).</summary>
    public static double[][] Slopes(double[][] u, double temperature, bool push)
    {
        int n = u.Length;
        double[][] result = new double[n][];
        for (int i = 0; i < n; i++)
        {
            result[i] = new double[2];
        }
        for (int i = 0; i < n; i++)
        {
            double[] p = push ? Attention(u, i, temperature) : new double[n];
            for (int k = 0; k < n; k++)
            {
                if (k == i)
                {
                    continue;
                }
                double rate = (p[k] - (k == Partner(i) ? 1.0 : 0.0)) / (temperature * n);
                // s(i, k) = u[i] . u[k] depends on both ends.
                result[i][0] += rate * u[k][0];
                result[i][1] += rate * u[k][1];
                result[k][0] += rate * u[i][0];
                result[k][1] += rate * u[i][1];
            }
        }
        return result;
    }

    /// <summary>One step of gradient descent, then every embedding is put back on the circle.</summary>
    public static void Step(double[][] u, double temperature, bool push, double rate)
    {
        double[][] g = Slopes(u, temperature, push);
        for (int i = 0; i < u.Length; i++)
        {
            u[i] = OntoCircle(u[i][0] - rate * g[i][0], u[i][1] - rate * g[i][1]);
        }
    }

    /// <summary>The mean similarity of a view and its partner: 1 when every pair has met.</summary>
    public static double OwnPair(double[][] u)
    {
        double total = 0.0;
        for (int i = 0; i < u.Length; i++)
        {
            total += Similarity(u[i], u[Partner(i)]);
        }
        return total / u.Length;
    }

    /// <summary>The mean, over views, of the similarity to the closest view of a different item.</summary>
    public static double NearestOther(double[][] u)
    {
        double total = 0.0;
        for (int i = 0; i < u.Length; i++)
        {
            double best = -1.0;
            for (int k = 0; k < u.Length; k++)
            {
                if (k != i && k != Partner(i))
                {
                    best = Math.Max(best, Similarity(u[i], u[k]));
                }
            }
            total += best;
        }
        return total / u.Length;
    }

    /// <summary>Points around the unit circle, for the picture only.</summary>
    private static List<(double X, double Y)> Circle(int segments)
    {
        var points = new List<(double X, double Y)>();
        for (int k = 0; k < segments; k++)
        {
            double angle = 2.0 * Fmath.Pi * k / segments;
            points.Add((Fmath.Cos(angle), Fmath.Sin(angle)));
        }
        return points;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        List<string> names = input.GetProperty("items").EnumerateArray().Select(name => name.GetString()!).ToList();
        double temperature = input.GetProperty("temperature").GetDouble();
        bool push = input.GetProperty("push").GetBoolean();
        double startSpread = input.GetProperty("start_spread").GetDouble();
        double rate = input.GetProperty("rate").GetDouble();
        var prng = new Prng(input.GetProperty("seed").GetUInt64());
        // An untrained start: every embedding is the same direction plus a little noise.
        double[][] u = new double[2 * names.Count][];
        for (int i = 0; i < u.Length; i++)
        {
            double dx = prng.NextGaussian() * startSpread;
            double dy = prng.NextGaussian() * startSpread;
            u[i] = OntoCircle(1.0 + dx, dy);
        }

        TracedPlane plane = t.Plane("embeddings", input.GetProperty("plane"));
        plane.Path("unit circle", Circle(48), true);
        var points = new List<int>();
        for (int i = 0; i < u.Length; i++)
        {
            int point = plane.Add(u[i][0], u[i][1], names[i / 2] + (i % 2 + 1));
            plane.Group(point, i / 2);
            points.Add(point);
        }
        TracedPlot chart = t.Plot("similarity", ["own pair", "nearest other item"], "epoch", "similarity");
        TracedPlot lossChart = t.Plot("loss", ["loss"], "epoch", "loss");
        t.Set("temperature", temperature);
        t.Set("epoch", 0);
        chart.Add("own pair", 0, OwnPair(u));
        chart.Add("nearest other item", 0, NearestOther(u));
        lossChart.Add("loss", 0, Loss(u, temperature, push));
        if (!push)
        {
            t.Note("The push-apart term is switched off: only the pull between the two views of an item is left");
        }

        int epochs = input.GetProperty("epochs").GetInt32();
        int every = input.GetProperty("every").GetInt32();
        for (int epoch = 1; epoch <= epochs; epoch++)
        {
            Step(u, temperature, push, rate);
            if (epoch % every == 0 || epoch == epochs)
            {
                t.Set("epoch", epoch);
                for (int i = 0; i < u.Length; i++)
                {
                    plane.Move(points[i], u[i][0], u[i][1]);
                }
                chart.Add("own pair", epoch, OwnPair(u));
                chart.Add("nearest other item", epoch, NearestOther(u));
                lossChart.Add("loss", epoch, Loss(u, temperature, push));
            }
        }

        double pair = OwnPair(u);
        double other = NearestOther(u);
        t.Set("own pair", pair);
        t.Set("nearest other item", other);
        // With the items spread evenly round the circle, neighbours would be this similar and no more.
        double even = Fmath.Cos(2.0 * Fmath.Pi / names.Count);
        if (other > 0.9)
        {
            t.Note("Other items are as close as the partner: the embedding cannot tell items apart");
        }
        else if (pair > 0.9 && other > even + 0.15)
        {
            t.Note("Each pair has met, but the items are still crowded together, not spread evenly round the circle: the push apart has been weak");
        }
        else if (pair > 0.9)
        {
            t.Note("Each pair has met and the items stand apart: similarity now means same item");
        }
        else
        {
            t.Note("The pairs have not met yet");
        }
    }
}
