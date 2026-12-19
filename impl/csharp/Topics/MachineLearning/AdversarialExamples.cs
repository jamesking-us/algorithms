// Adversarial examples: a small, well-aimed change to an input that flips a classifier's answer.
//
// A classifier is trained here on generated points (logistic regression, or a network with one hidden layer).
// Then one correctly classified point is moved by the fast gradient sign method: every coordinate changes by
// the same small amount, up or down according to the sign of the slope of the loss with respect to that
// coordinate. Steps of growing size are tried until the answer flips, and random steps of that size are
// tried for comparison.
using System.Text.Json;
using Algoviz;

namespace Topics.MachineLearning;

public static class AdversarialExamples
{
    /// <summary>The training points and their classes (0 or 1).
    /// "blobs": the classes alternate; class 1 is centred at +shift in every coordinate and class 0 at -shift,
    /// with Gaussian noise of the given spread. "ring": points spread evenly over a square; class 1 inside a
    /// circle.</summary>
    public static (double[][] Points, int[] Labels) MakeData(Prng prng, JsonElement spec, int dim)
    {
        int count = spec.GetProperty("count").GetInt32();
        double[][] points = new double[count][];
        int[] labels = new int[count];
        for (int k = 0; k < count; k++)
        {
            if (spec.GetProperty("kind").GetString() == "ring")
            {
                double radius = spec.GetProperty("radius").GetDouble();
                double x = 2.0 * prng.NextDouble() - 1.0;
                double y = 2.0 * prng.NextDouble() - 1.0;
                points[k] = [x, y];
                labels[k] = x * x + y * y < radius * radius ? 1 : 0;
            }
            else
            {
                int label = k % 2;
                double shift = spec.GetProperty("shift").GetDouble();
                double centre = label == 1 ? shift : -shift;
                double[] point = new double[dim];
                for (int i = 0; i < dim; i++)
                {
                    double bump = prng.NextGaussian();
                    point[i] = centre + spec.GetProperty("spread").GetDouble() * bump;
                }
                points[k] = point;
                labels[k] = label;
            }
        }
        return (points, labels);
    }

    /// <summary>log(sigmoid(x)), arranged so that neither tail overflows.</summary>
    public static double LogSigmoid(double x) =>
        x >= 0.0 ? -Fmath.Log(1.0 + Fmath.Exp(-x)) : x - Fmath.Log(1.0 + Fmath.Exp(x));

    /// <summary>What the attack needs from a classifier: a score (above 0 means class 1), the slope of the
    /// loss with respect to the input, and a way to train it.</summary>
    public interface IModel
    {
        double Score(double[] x);
        double[] InputSlope(double[] x, int label);
        void Step(double[][] points, int[] labels, double rate);
    }

    /// <summary>Logistic regression: score = w·x + b, and the probability of class 1 is sigmoid(score).</summary>
    public sealed class Logistic(int dim) : IModel
    {
        public double[] Weights { get; } = new double[dim];
        public double Bias { get; private set; }

        public double Score(double[] x)
        {
            double total = Bias;
            for (int i = 0; i < x.Length; i++)
            {
                total += Weights[i] * x[i];
            }
            return total;
        }

        /// <summary>The slope of the loss with respect to each coordinate of the input: (p - label)·w.</summary>
        public double[] InputSlope(double[] x, int label)
        {
            double error = Fmath.Sigmoid(Score(x)) - label;
            return Weights.Select(w => error * w).ToArray();
        }

        /// <summary>One step of gradient descent on the mean loss over all the points.</summary>
        public void Step(double[][] points, int[] labels, double rate)
        {
            double[] slope = new double[Weights.Length];
            double biasSlope = 0.0;
            for (int k = 0; k < points.Length; k++)
            {
                double error = Fmath.Sigmoid(Score(points[k])) - labels[k];
                for (int i = 0; i < slope.Length; i++)
                {
                    slope[i] += error * points[k][i];
                }
                biasSlope += error;
            }
            int count = points.Length;
            for (int i = 0; i < slope.Length; i++)
            {
                Weights[i] -= rate * slope[i] / count;
            }
            Bias -= rate * biasSlope / count;
        }
    }

    /// <summary>One hidden layer of tanh units: score = v·tanh(W·x + c) + b.</summary>
    public sealed class Network : IModel
    {
        private readonly double[][] _w;
        private readonly double[] _c;
        private readonly double[] _v;
        private double _bias;

        public Network(int dim, int hidden, Prng prng)
        {
            _w = new double[hidden][];
            for (int j = 0; j < hidden; j++)
            {
                _w[j] = new double[dim];
                for (int i = 0; i < dim; i++)
                {
                    _w[j][i] = prng.NextGaussian();
                }
            }
            _c = new double[hidden];
            _v = new double[hidden];
            for (int j = 0; j < hidden; j++)
            {
                _v[j] = prng.NextGaussian() * 0.5;
            }
        }

        public double[] Hidden(double[] x)
        {
            double[] values = new double[_c.Length];
            for (int j = 0; j < _c.Length; j++)
            {
                double total = _c[j];
                for (int i = 0; i < x.Length; i++)
                {
                    total += _w[j][i] * x[i];
                }
                values[j] = Fmath.Tanh(total);
            }
            return values;
        }

        public double Score(double[] x)
        {
            double[] h = Hidden(x);
            double total = _bias;
            for (int j = 0; j < h.Length; j++)
            {
                total += _v[j] * h[j];
            }
            return total;
        }

        /// <summary>Backpropagation carried one step further than training needs: down to the input
        /// itself.</summary>
        public double[] InputSlope(double[] x, int label)
        {
            double[] h = Hidden(x);
            double total = _bias;
            for (int j = 0; j < h.Length; j++)
            {
                total += _v[j] * h[j];
            }
            double error = Fmath.Sigmoid(total) - label;
            double[] slope = new double[x.Length];
            for (int j = 0; j < h.Length; j++)
            {
                double back = error * _v[j] * (1.0 - h[j] * h[j]);
                for (int i = 0; i < x.Length; i++)
                {
                    slope[i] += back * _w[j][i];
                }
            }
            return slope;
        }

        /// <summary>One step of gradient descent on the mean loss over all the points.</summary>
        public void Step(double[][] points, int[] labels, double rate)
        {
            int hidden = _c.Length;
            int dim = points[0].Length;
            double[][] wSlope = new double[hidden][];
            for (int j = 0; j < hidden; j++)
            {
                wSlope[j] = new double[dim];
            }
            double[] cSlope = new double[hidden];
            double[] vSlope = new double[hidden];
            double biasSlope = 0.0;
            for (int k = 0; k < points.Length; k++)
            {
                double[] h = Hidden(points[k]);
                double total = _bias;
                for (int j = 0; j < hidden; j++)
                {
                    total += _v[j] * h[j];
                }
                double error = Fmath.Sigmoid(total) - labels[k];
                biasSlope += error;
                for (int j = 0; j < hidden; j++)
                {
                    vSlope[j] += error * h[j];
                    double back = error * _v[j] * (1.0 - h[j] * h[j]);
                    cSlope[j] += back;
                    for (int i = 0; i < dim; i++)
                    {
                        wSlope[j][i] += back * points[k][i];
                    }
                }
            }
            int count = points.Length;
            for (int j = 0; j < hidden; j++)
            {
                _v[j] -= rate * vSlope[j] / count;
                _c[j] -= rate * cSlope[j] / count;
                for (int i = 0; i < dim; i++)
                {
                    _w[j][i] -= rate * wSlope[j][i] / count;
                }
            }
            _bias -= rate * biasSlope / count;
        }
    }

    /// <summary>The mean of -log(probability given to the true class).</summary>
    public static double MeanLoss(IModel model, double[][] points, int[] labels)
    {
        double total = 0.0;
        for (int k = 0; k < points.Length; k++)
        {
            double score = model.Score(points[k]);
            total -= labels[k] == 1 ? LogSigmoid(score) : LogSigmoid(-score);
        }
        return total / points.Length;
    }

    public static int Predicts(IModel model, double[] x) => model.Score(x) > 0.0 ? 1 : 0;

    /// <summary>The probability the model gives to the point's true class, as a whole percentage.</summary>
    public static int TrueClassPercent(IModel model, double[] x, int label)
    {
        double score = model.Score(x);
        return (int)(Fmath.Sigmoid(label == 1 ? score : -score) * 100.0 + 0.5);
    }

    /// <summary>A correctly classified point: the one nearest the boundary, the surest one, or the one in the
    /// middle. Points are ranked by how far their score is from 0, ties going to the earlier point. Returns -1
    /// if the model gets every point wrong.</summary>
    public static int PickPoint(IModel model, double[][] points, int[] labels, string rule)
    {
        var ranked = new List<int>();
        for (int k = 0; k < points.Length; k++)
        {
            if (Predicts(model, points[k]) == labels[k])
            {
                ranked.Add(k);
            }
        }
        for (int a = 1; a < ranked.Count; a++)
        {
            int b = a;
            while (b > 0 && Math.Abs(model.Score(points[ranked[b]])) < Math.Abs(model.Score(points[ranked[b - 1]])))
            {
                (ranked[b], ranked[b - 1]) = (ranked[b - 1], ranked[b]);
                b--;
            }
        }
        if (ranked.Count == 0)
        {
            return -1;
        }
        return rule switch
        {
            "nearest" => ranked[0],
            "surest" => ranked[^1],
            _ => ranked[ranked.Count / 2],
        };
    }

    private static double Sign(double x) => x > 0.0 ? 1.0 : x < 0.0 ? -1.0 : 0.0;

    /// <summary>The point with every coordinate changed by `size` in its given direction (+1, -1 or 0).</summary>
    public static double[] Moved(double[] x, double[] directions, double size)
    {
        double[] there = new double[x.Length];
        for (int i = 0; i < x.Length; i++)
        {
            there[i] = x[i] + size * directions[i];
        }
        return there;
    }

    /// <summary>Up or down for each coordinate, by coin flip.</summary>
    private static double[] RandomSigns(Prng prng, int dim)
    {
        double[] signs = new double[dim];
        for (int i = 0; i < dim; i++)
        {
            signs[i] = prng.NextInt(2) == 1 ? 1.0 : -1.0;
        }
        return signs;
    }

    /// <summary>Where the line w·x + b = 0 crosses the edges of the picture: two points, unless it misses the
    /// picture.</summary>
    private static List<(double X, double Y)> BoundaryLine(Logistic model, TracedPlane plane)
    {
        double wx = model.Weights[0];
        double wy = model.Weights[1];
        var ends = new List<(double X, double Y)>();
        if (wy != 0.0)
        {
            foreach (double x in new[] { plane.XMin, plane.XMax })
            {
                double y = -(model.Bias + wx * x) / wy;
                if (plane.YMin <= y && y <= plane.YMax)
                {
                    ends.Add((x, y));
                }
            }
        }
        if (wx != 0.0)
        {
            foreach (double y in new[] { plane.YMin, plane.YMax })
            {
                double x = -(model.Bias + wy * y) / wx;
                if (plane.XMin < x && x < plane.XMax)
                {
                    ends.Add((x, y));
                }
            }
        }
        return ends.Take(2).ToList();
    }

    /// <summary>A value in hundredths, rounded half away from zero, so that it can be drawn as a bar.</summary>
    private static int Hundredths(double x)
    {
        double scaled = x * 100.0;
        return scaled >= 0.0 ? (int)(scaled + 0.5) : -(int)(-scaled + 0.5);
    }

    private static void AttackRow(TracedGrid table, string label, double size, int percent, bool flipped)
    {
        int row = table.AddRow(label);
        table.SetReal(row, 0, size);
        table.Set(row, 1, percent);
        table.SetText(row, 2, flipped ? "yes" : "no");
        if (flipped)
        {
            table.Mark(row, 2, "target");
        }
    }

    public static void Run(JsonElement input, Tracer t)
    {
        int dim = input.GetProperty("dim").GetInt32();
        var prng = new Prng(input.GetProperty("seed").GetUInt64());
        (double[][] points, int[] labels) = MakeData(prng, input.GetProperty("data"), dim);
        bool isNetwork = input.GetProperty("model").GetString() == "network";
        IModel model = isNetwork ? new Network(dim, input.GetProperty("hidden").GetInt32(), prng) : new Logistic(dim);
        t.Legend("target", "Flipped");
        t.Legend("pivot", "The point attacked");
        t.Legend("done", "Gradient-sign step");
        t.Legend("visited", "Random step");

        bool flat = dim == 2; // two inputs can be drawn as a picture; more are drawn as bars
        TracedPlane? plane = null;
        var dots = new List<int>();
        if (flat)
        {
            plane = t.Plane("points", input.GetProperty("plane"));
            for (int k = 0; k < points.Length; k++)
            {
                dots.Add(plane.Add(points[k][0], points[k][1], null, labels[k] == 1 ? "diamond" : "dot"));
            }
        }
        TracedPlot chart = t.Plot("loss", ["loss"], "epoch", "training loss");
        chart.Add("loss", 0, MeanLoss(model, points, labels));
        int epochs = input.GetProperty("epochs").GetInt32();
        int every = input.GetProperty("every").GetInt32();
        double rate = input.GetProperty("rate").GetDouble();
        for (int epoch = 1; epoch <= epochs; epoch++)
        {
            model.Step(points, labels, rate);
            if (epoch % every == 0 || epoch == epochs)
            {
                chart.Add("loss", epoch, MeanLoss(model, points, labels));
            }
        }
        int right = 0;
        for (int k = 0; k < points.Length; k++)
        {
            if (Predicts(model, points[k]) == labels[k])
            {
                right++;
            }
        }
        t.Set("training accuracy %", (int)(right * 100.0 / points.Length + 0.5));
        if (plane != null)
        {
            plane.SetField(33, 33, (x, y) => Fmath.Sigmoid(model.Score([x, y])));
            if (model is Logistic line)
            {
                List<(double X, double Y)> ends = BoundaryLine(line, plane);
                if (ends.Count == 2)
                {
                    plane.Path("boundary", ends);
                }
            }
        }

        int target = PickPoint(model, points, labels, input.GetProperty("pick").GetString()!);
        if (target < 0)
        {
            t.Note("The classifier gets every point wrong: there is no correct answer to flip");
            return;
        }
        double[] point = points[target];
        int label = labels[target];
        double[] slope = model.InputSlope(point, label);
        double[] directions = slope.Select(Sign).ToArray();
        TracedGrid table = t.Table("attack", [], ["step size", "true class %", "flipped"]);
        int before = TrueClassPercent(model, point, label);
        t.Set("true class % before", before);
        TracedArray? inputs = null;
        if (plane != null)
        {
            plane.Mark(dots[target], "pivot");
            t.Note($"The point attacked is a class {label} point the classifier gives {before}% to; the loss rises fastest along the gradient's signs");
        }
        else
        {
            inputs = t.Array("input x 100", point.Select(Hundredths));
            t.Note($"A class {label} point with {dim} inputs, given {before}%; each bar is one input, in hundredths");
        }

        // Try steps of growing size along the signs of the gradient until the answer flips.
        double found = 0.0;
        int foundHundredths = 0; // the step size as a whole number of hundredths, for the notes
        int mark = -1;
        foreach (JsonElement entry in input.GetProperty("sizes").EnumerateArray())
        {
            int step = entry.GetInt32();
            double size = step / 100.0;
            double[] there = Moved(point, directions, size);
            bool flipped = Predicts(model, there) != label;
            AttackRow(table, "sign step", size, TrueClassPercent(model, there, label), flipped);
            if (plane != null)
            {
                if (mark < 0)
                {
                    mark = plane.Add(there[0], there[1], "moved", label == 1 ? "diamond" : "dot");
                }
                else
                {
                    plane.Move(mark, there[0], there[1]);
                }
                plane.Path("sign step", [(point[0], point[1]), (there[0], there[1])], false, "done");
            }
            if (flipped)
            {
                found = size;
                foundHundredths = step;
                plane?.Mark(mark, "target");
                break;
            }
        }
        if (foundHundredths == 0)
        {
            t.Note("None of these step sizes flips the answer: this point is too far from the boundary for them");
            return;
        }
        t.Set("smallest step that flips", found);

        TracedPlot? walk = null;
        if (inputs != null)
        {
            // Change the inputs one at a time and watch the score: every change pushes it the same way.
            walk = t.Plot("score", ["sign step", "random step"], "inputs changed", "score (below 0 is class 0)");
            double[] current = (double[])point.Clone();
            walk.Add("sign step", 0, model.Score(current));
            for (int i = 0; i < dim; i++)
            {
                current[i] = point[i] + found * directions[i];
                inputs.Set(i, Hundredths(current[i]));
                walk.Add("sign step", i + 1, model.Score(current));
            }
        }

        int tries = input.GetProperty("random").GetInt32();
        int flips = 0;
        for (int k = 0; k < tries; k++)
        {
            double[] signs = RandomSigns(prng, dim);
            double[] there = Moved(point, signs, found);
            bool flipped = Predicts(model, there) != label;
            if (flipped)
            {
                flips++;
            }
            if (plane != null)
            {
                AttackRow(table, $"random {k + 1}", found, TrueClassPercent(model, there, label), flipped);
                plane.Path($"random {k + 1}", [(point[0], point[1]), (there[0], there[1])], false, "visited");
            }
            else if (k == 0)
            {
                double[] current = (double[])point.Clone();
                walk!.Add("random step", 0, model.Score(current));
                for (int i = 0; i < dim; i++)
                {
                    current[i] = there[i];
                    walk.Add("random step", i + 1, model.Score(current));
                }
            }
        }
        if (tries > 0)
        {
            t.Set("random steps tried", tries);
            t.Set("random steps that flipped", flips);
        }
        if (!flat && tries > 0)
        {
            t.Note($"Each input moved by {foundHundredths} hundredths; all {dim} changes push the score the same way and add up. Of {tries} random steps of the same size, {flips} flipped the answer");
        }
        else if (!flat)
        {
            t.Note($"Each input moved by {foundHundredths} hundredths; all {dim} changes push the score the same way and add up");
        }
        else if (tries > 0 && flips == 0)
        {
            t.Note($"None of {tries} random steps of the same size flips the answer, though with only two coordinates about one in four would by chance");
        }
        else if (tries > 0)
        {
            t.Note($"{tries - flips} of {tries} random steps of the same size leave the answer alone; with only two coordinates, one random choice of signs in four is the gradient's own");
        }
        else
        {
            t.Note($"A step of {foundHundredths} hundredths per coordinate is enough to carry the point across the boundary");
        }
    }
}
