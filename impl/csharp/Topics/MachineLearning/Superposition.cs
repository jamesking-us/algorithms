// Superposition: a layer with 2 hidden numbers learns to carry more than 2 features, if the features are sparse.
//
// The toy model squeezes n features through 2 hidden dimensions and back: h = W·x, then x' = ReLU(Wᵀ·h + b).
// Column i of W is the direction feature i is given on the plane. Gradient descent with momentum trains W and
// b on examples in which each feature is absent with probability `sparsity`, to rebuild every feature, each
// weighted by its importance. Nothing tells the model how to arrange the directions: the pentagon is learned.
using System.Text.Json;
using Algoviz;

namespace Topics.MachineLearning;

public static class Superposition
{
    /// <summary>Each feature is 0 with probability `sparsity`, and otherwise uniform between 0 and 1.</summary>
    public static double[][] MakeExamples(Prng prng, int count, int features, double sparsity)
    {
        double[][] examples = new double[count][];
        for (int n = 0; n < count; n++)
        {
            double[] x = new double[features];
            for (int i = 0; i < features; i++)
            {
                double value = prng.NextDouble();
                double keep = prng.NextDouble();
                x[i] = keep >= sparsity ? value : 0.0;
            }
            examples[n] = x;
        }
        return examples;
    }

    /// <summary>W has one row per hidden dimension and one column per feature; B has one bias per feature.</summary>
    public sealed class ToyModel
    {
        public double[][] W { get; }
        public double[] B { get; }
        private readonly double[][] _wVelocity;
        private readonly double[] _bVelocity;

        public ToyModel(int features, int hidden, Prng prng, double scale)
        {
            W = new double[hidden][];
            _wVelocity = new double[hidden][];
            for (int k = 0; k < hidden; k++)
            {
                W[k] = new double[features];
                _wVelocity[k] = new double[features];
                for (int i = 0; i < features; i++)
                {
                    W[k][i] = prng.NextGaussian() * scale;
                }
            }
            B = new double[features];
            _bVelocity = new double[features];
        }

        /// <summary>h = W·x: every feature present adds its own direction, scaled by its value.</summary>
        public double[] Squeeze(double[] x)
        {
            double[] h = new double[W.Length];
            for (int k = 0; k < W.Length; k++)
            {
                double total = 0.0;
                for (int i = 0; i < x.Length; i++)
                {
                    total += W[k][i] * x[i];
                }
                h[k] = total;
            }
            return h;
        }

        /// <summary>Wᵀ·h + b: how far h reaches along each feature's direction, plus that feature's bias.</summary>
        public double[] Scores(double[] h)
        {
            double[] z = new double[B.Length];
            for (int i = 0; i < B.Length; i++)
            {
                double total = B[i];
                for (int k = 0; k < h.Length; k++)
                {
                    total += W[k][i] * h[k];
                }
                z[i] = total;
            }
            return z;
        }

        /// <summary>x' = ReLU(Wᵀ·W·x + b). The ReLU throws away small negative leftovers from other features.</summary>
        public double[] Rebuild(double[] x)
        {
            double[] y = Scores(Squeeze(x));
            for (int i = 0; i < y.Length; i++)
            {
                if (!(y[i] > 0.0))
                {
                    y[i] = 0.0;
                }
            }
            return y;
        }

        /// <summary>The squared error of the rebuilt features, each weighted by its importance, averaged over
        /// examples.</summary>
        public double Loss(double[][] examples, double[] importance)
        {
            double total = 0.0;
            foreach (double[] x in examples)
            {
                double[] y = Rebuild(x);
                for (int i = 0; i < x.Length; i++)
                {
                    total += importance[i] * (y[i] - x[i]) * (y[i] - x[i]);
                }
            }
            return total / examples.Length;
        }

        /// <summary>One step of gradient descent with momentum on all the examples.</summary>
        public void Step(double[][] examples, double[] importance, double rate, double momentum)
        {
            int features = B.Length;
            int hidden = W.Length;
            double[][] wSlope = new double[hidden][];
            for (int k = 0; k < hidden; k++)
            {
                wSlope[k] = new double[features];
            }
            double[] bSlope = new double[features];
            double[] delta = new double[features];
            foreach (double[] x in examples)
            {
                double[] h = Squeeze(x);
                double[] z = Scores(h);
                // The slope of the loss at each output; a ReLU that is switched off passes nothing back.
                for (int i = 0; i < features; i++)
                {
                    delta[i] = z[i] > 0.0 ? 2.0 * importance[i] * (z[i] - x[i]) : 0.0;
                }
                for (int i = 0; i < features; i++)
                {
                    bSlope[i] += delta[i];
                }
                for (int k = 0; k < hidden; k++)
                {
                    double back = 0.0; // the error as seen from hidden dimension k
                    for (int i = 0; i < features; i++)
                    {
                        back += W[k][i] * delta[i];
                    }
                    for (int i = 0; i < features; i++)
                    {
                        // W is used twice: to read h out (h[k] * delta[i]) and to write it (back * x[i]).
                        wSlope[k][i] += h[k] * delta[i] + back * x[i];
                    }
                }
            }
            int count = examples.Length;
            for (int k = 0; k < hidden; k++)
            {
                for (int i = 0; i < features; i++)
                {
                    _wVelocity[k][i] = momentum * _wVelocity[k][i] - rate * wSlope[k][i] / count;
                    W[k][i] += _wVelocity[k][i];
                }
            }
            for (int i = 0; i < features; i++)
            {
                _bVelocity[i] = momentum * _bVelocity[i] - rate * bSlope[i] / count;
                B[i] += _bVelocity[i];
            }
        }

        /// <summary>(WᵀW)[i][j]: how strongly feature j shows up in the output for feature i.</summary>
        public double Overlap(int i, int j)
        {
            double total = 0.0;
            foreach (double[] row in W)
            {
                total += row[i] * row[j];
            }
            return total;
        }
    }

    /// <summary>Each feature's direction as a point with a line from the origin.</summary>
    private static void Draw(ToyModel model, List<string> names, TracedPlane plane, List<int> points)
    {
        for (int i = 0; i < points.Count; i++)
        {
            double x = model.W[0][i];
            double y = model.W[1][i];
            plane.Move(points[i], x, y);
            plane.Path(names[i], [(0.0, 0.0), (x, y)]);
        }
    }

    /// <summary>Features whose direction is at least half a unit long: the model rebuilds these.</summary>
    public static int CountKept(ToyModel model)
    {
        int kept = 0;
        for (int i = 0; i < model.B.Length; i++)
        {
            if (model.Overlap(i, i) >= 0.25)
            {
                kept++;
            }
        }
        return kept;
    }

    /// <summary>x rounded to two decimals, so that the table shows short numbers.</summary>
    public static double TwoDecimals(double x)
    {
        double scaled = x * 100.0;
        long whole = scaled >= 0.0 ? (long)(scaled + 0.5) : -(long)(-scaled + 0.5);
        return whole / 100.0;
    }

    /// <summary>W transpose W, and the biases in a last column.</summary>
    private static void ShowOverlap(ToyModel model, TracedGrid table)
    {
        int features = model.B.Length;
        for (int i = 0; i < features; i++)
        {
            for (int j = 0; j < features; j++)
            {
                table.SetReal(i, j, TwoDecimals(model.Overlap(i, j)));
            }
            table.SetReal(i, features, TwoDecimals(model.B[i]));
        }
    }

    public static void Run(JsonElement input, Tracer t)
    {
        List<string> names = input.GetProperty("names").EnumerateArray().Select(name => name.GetString()!).ToList();
        double[] importance = input.GetProperty("importance").EnumerateArray().Select(v => v.GetDouble()).ToArray();
        int features = names.Count;
        double sparsity = input.GetProperty("sparsity").GetDouble();
        var prng = new Prng(input.GetProperty("seed").GetUInt64());
        double[][] examples = MakeExamples(prng, input.GetProperty("examples").GetInt32(), features, sparsity);
        var model = new ToyModel(features, 2, prng, input.GetProperty("start").GetDouble());

        TracedPlane plane = t.Plane("directions", input.GetProperty("plane"));
        var points = new List<int>();
        for (int i = 0; i < features; i++)
        {
            int point = plane.Add(model.W[0][i], model.W[1][i], names[i]);
            plane.Group(point, i);
            plane.Path(names[i], [(0.0, 0.0), (model.W[0][i], model.W[1][i])]);
            points.Add(point);
        }
        TracedPlot chart = t.Plot("loss", ["loss"], "epoch", "weighted squared error");
        t.Set("sparsity", sparsity);
        t.Set("epoch", 0);
        chart.Add("loss", 0, model.Loss(examples, importance));

        int epochs = input.GetProperty("epochs").GetInt32();
        int every = input.GetProperty("every").GetInt32();
        double rate = input.GetProperty("rate").GetDouble();
        double momentum = input.GetProperty("momentum").GetDouble();
        for (int epoch = 1; epoch <= epochs; epoch++)
        {
            model.Step(examples, importance, rate, momentum);
            if (epoch % every == 0 || epoch == epochs)
            {
                t.Set("epoch", epoch);
                Draw(model, names, plane, points);
                chart.Add("loss", epoch, model.Loss(examples, importance));
            }
        }

        // W transpose W: 1 on the diagonal means the feature is rebuilt, anything off it is interference.
        TracedGrid table = t.Table("overlap", names, [.. names, "bias"]);
        ShowOverlap(model, table);
        int kept = CountKept(model);
        t.Set("features kept", kept);
        if (kept > 2)
        {
            t.Note($"{kept} features share 2 dimensions: they cannot all be at right angles, so some of them overlap");
        }
        else
        {
            t.Note($"{kept} of {features} features keep a direction; the others are left with almost none");
        }
    }
}
