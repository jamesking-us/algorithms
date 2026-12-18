// Calibration: does a classifier that says "90% sure" turn out right 90% of the time?
//
// The predictions are sorted into bins by confidence, and each bin's mean confidence is compared with the
// share of its predictions that were right: the reliability diagram. The expected calibration error (ECE)
// is the average gap. Temperature scaling then divides every score by one number T, chosen to minimise the
// negative log-likelihood, and the diagram is drawn again. The predictions are made up by a stated rule.
using System.Text.Json;
using Algoviz;

namespace Topics.MachineLearning;

public static class Calibration
{
    private const double Golden = 0.6180339887498949; // (sqrt(5) - 1) / 2

    /// <summary>The stand-in classifier. Each prediction has a true margin m: it is right with probability
    /// sigmoid(m). What the classifier reports is a distorted score: m times a factor ("scale"), or
    /// m * m / pivot ("twist"), which is too small below the pivot and too large above it.</summary>
    public static (double[] Scores, bool[] Right) MakePredictions(Prng prng, int count, double maxMargin, JsonElement rule)
    {
        double[] scores = new double[count];
        bool[] right = new bool[count];
        bool scale = rule.GetProperty("kind").GetString() == "scale";
        for (int k = 0; k < count; k++)
        {
            double margin = maxMargin * prng.NextDouble();
            double chance = prng.NextDouble();
            right[k] = chance < Fmath.Sigmoid(margin);
            if (scale)
            {
                scores[k] = margin * rule.GetProperty("factor").GetDouble();
            }
            else
            {
                scores[k] = margin * margin / rule.GetProperty("pivot").GetDouble();
            }
        }
        return (scores, right);
    }

    /// <summary>log(sigmoid(x)), arranged so that neither tail overflows.</summary>
    public static double LogSigmoid(double x)
    {
        if (x >= 0.0)
        {
            return -Fmath.Log(1.0 + Fmath.Exp(-x));
        }
        return x - Fmath.Log(1.0 + Fmath.Exp(x));
    }

    /// <summary>The mean of -log(probability given to what actually happened), with every score divided by T.</summary>
    public static double NegativeLogLikelihood(double[] scores, bool[] right, double temperature)
    {
        double total = 0.0;
        for (int k = 0; k < scores.Length; k++)
        {
            double scaled = scores[k] / temperature;
            total -= right[k] ? LogSigmoid(scaled) : LogSigmoid(-scaled);
        }
        return total / scores.Length;
    }

    /// <summary>Predictions grouped by confidence, in equal slices of the range from 0.5 to 1.</summary>
    public sealed class Bins
    {
        public int[] Count { get; }
        public double[] Confidence { get; } // the sum of the confidences in the bin
        public int[] Right { get; }
        public int Total { get; }

        public Bins(double[] scores, bool[] right, double temperature, int count)
        {
            Count = new int[count];
            Confidence = new double[count];
            Right = new int[count];
            Total = scores.Length;
            for (int k = 0; k < scores.Length; k++)
            {
                double confidence = Fmath.Sigmoid(scores[k] / temperature);
                int b = Math.Min(count - 1, (int)((confidence - 0.5) * 2.0 * count));
                Count[b]++;
                Confidence[b] += confidence;
                if (right[k])
                {
                    Right[b]++;
                }
            }
        }

        public double MeanConfidence(int b) => Confidence[b] / Count[b];

        public double Accuracy(int b) => (double)Right[b] / Count[b];

        /// <summary>The gap between confidence and accuracy in each bin, weighted by the share of predictions in it.</summary>
        public double ExpectedCalibrationError()
        {
            double total = 0.0;
            for (int b = 0; b < Count.Length; b++)
            {
                if (Count[b] > 0)
                {
                    double gap = Accuracy(b) - MeanConfidence(b);
                    total += Count[b] * (gap >= 0.0 ? gap : -gap);
                }
            }
            return total / Total;
        }
    }

    /// <summary>A share between 0 and 1 as a whole percentage.</summary>
    public static int Percent(double x) => (int)(x * 100.0 + 0.5);

    /// <summary>Fill the table and draw one point per bin on the reliability diagram, joined by a line.</summary>
    private static List<int> Show(Bins bins, TracedGrid table, TracedPlane diagram, string name, string state)
    {
        var points = new List<int>();
        var line = new List<(double X, double Y)>();
        for (int b = 0; b < bins.Count.Length; b++)
        {
            table.Set(b, 0, bins.Count[b]);
            if (bins.Count[b] == 0)
            {
                for (int column = 1; column < 4; column++)
                {
                    table.SetText(b, column, "-");
                }
                continue;
            }
            double confidence = bins.MeanConfidence(b);
            double accuracy = bins.Accuracy(b);
            table.Set(b, 1, Percent(confidence));
            table.Set(b, 2, Percent(accuracy));
            table.Set(b, 3, Percent(accuracy) - Percent(confidence));
            points.Add(diagram.Add(confidence, accuracy, null, "diamond"));
            line.Add((confidence, accuracy));
        }
        diagram.Path(name, line, false, state);
        return points;
    }

    /// <summary>Scan a grid of temperatures for the lowest loss, then close in on the minimum by golden-section
    /// search. The loss is convex in 1 / T, so it has a single valley in T and narrowing a bracket around it is safe.</summary>
    public static double FitTemperature(double[] scores, bool[] right, double low, double high, int steps, TracedPlot chart)
    {
        double width = (high - low) / (steps - 1);
        double best = low;
        double bestLoss = 0.0;
        for (int k = 0; k < steps; k++)
        {
            double temperature = low + width * k;
            double loss = NegativeLogLikelihood(scores, right, temperature);
            chart.Add("loss", temperature, loss);
            if (k == 0 || loss < bestLoss)
            {
                best = temperature;
                bestLoss = loss;
            }
        }
        double a = Math.Max(low, best - width);
        double b = Math.Min(high, best + width);
        double left = b - Golden * (b - a);
        double rightSide = a + Golden * (b - a);
        double leftLoss = NegativeLogLikelihood(scores, right, left);
        double rightLoss = NegativeLogLikelihood(scores, right, rightSide);
        while (b - a > 1e-4)
        {
            if (leftLoss < rightLoss)
            {
                b = rightSide;
                rightSide = left;
                rightLoss = leftLoss;
                left = b - Golden * (b - a);
                leftLoss = NegativeLogLikelihood(scores, right, left);
            }
            else
            {
                a = left;
                left = rightSide;
                leftLoss = rightLoss;
                rightSide = a + Golden * (b - a);
                rightLoss = NegativeLogLikelihood(scores, right, rightSide);
            }
        }
        return (a + b) / 2.0;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        var prng = new Prng(input.GetProperty("seed").GetUInt64());
        var (scores, right) = MakePredictions(prng, input.GetProperty("count").GetInt32(),
            input.GetProperty("max_margin").GetDouble(), input.GetProperty("rule"));
        int count = input.GetProperty("bins").GetInt32();
        List<string> labels = Enumerable.Range(0, count)
            .Select(b => $"{50 + 50 * b / count}-{50 + 50 * (b + 1) / count}%").ToList();
        t.Legend("target", "Before scaling");
        t.Legend("done", "After scaling");

        TracedPlane diagram = t.Plane("reliability", input.GetProperty("plane"));
        diagram.Path("perfect calibration", [(0.5, 0.5), (1.0, 1.0)]);
        TracedGrid table = t.Table("bins", labels, ["count", "confidence %", "accuracy %", "gap"]);
        var before = new Bins(scores, right, 1.0, count);
        List<int> points = Show(before, table, diagram, "before", "target");
        double errorBefore = before.ExpectedCalibrationError();
        t.Set("ECE before", errorBefore);
        t.Set("loss before", NegativeLogLikelihood(scores, right, 1.0));

        TracedPlot chart = t.Plot("loss", ["loss"], "temperature", "negative log-likelihood");
        JsonElement search = input.GetProperty("search");
        double temperature = FitTemperature(scores, right, search.GetProperty("low").GetDouble(),
            search.GetProperty("high").GetDouble(), search.GetProperty("steps").GetInt32(), chart);
        t.Set("temperature", temperature);
        t.Set("loss after", NegativeLogLikelihood(scores, right, temperature));
        if (temperature > 0.95 && temperature < 1.05)
        {
            t.Note("The best temperature is almost exactly 1: dividing by it changes almost nothing");
        }
        else if (temperature > 1.0)
        {
            t.Note("The best temperature is above 1: dividing by it pulls every confidence towards 50%");
        }
        else
        {
            t.Note("The best temperature is below 1: dividing by it pushes every confidence away from 50%");
        }

        diagram.RemoveAll(points);
        var after = new Bins(scores, right, temperature, count);
        Show(after, table, diagram, "after", "done");
        double errorAfter = after.ExpectedCalibrationError();
        t.Set("ECE after", errorAfter);
        if (errorBefore < 0.03)
        {
            t.Note("The classifier was already calibrated: every bin was within a few points of the diagonal, and still is");
        }
        else if (errorAfter < errorBefore / 2.0)
        {
            t.Note("One number was enough: the bins now lie along the diagonal, and no prediction changed its answer");
        }
        else
        {
            t.Note("One temperature cannot fix this: it moves every confidence the same way, and the errors here point both ways");
        }
    }
}
