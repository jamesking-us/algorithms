// Split conformal prediction: turning a classifier's scores into sets of classes with a coverage promise.
//
// A calibration set the classifier has not seen gives one number per example: how far the classifier was from
// being sure of the true class. A high quantile of those numbers becomes a threshold, and for a new example
// every class that is not further off than the threshold goes into the prediction set. If the new examples
// are like the calibration ones, the true class is in the set at least as often as was asked for.
//
// The classifier itself is a stand-in: its scores are generated, stronger for the true class, plus noise.
using System.Text.Json;
using Algoviz;

namespace Topics.MachineLearning;

public static class ConformalPrediction
{
    /// <summary>A threshold no score can exceed: every class is included.</summary>
    public const double Everything = 2.0;

    public static double[] Softmax(double[] logits)
    {
        double[] exps = new double[logits.Length];
        for (int k = 0; k < logits.Length; k++)
        {
            exps[k] = Fmath.Exp(logits[k]);
        }
        double total = 0.0;
        foreach (double e in exps)
        {
            total += e;
        }
        for (int k = 0; k < exps.Length; k++)
        {
            exps[k] /= total;
        }
        return exps;
    }

    /// <summary>One example: its true class, and the probabilities the stand-in classifier gives to each
    /// class.</summary>
    public sealed class Example
    {
        public int Label { get; }
        public double[] Probabilities { get; }

        public Example(Prng prng, int classes, double strength)
        {
            Label = prng.NextInt(classes);
            double[] logits = new double[classes];
            for (int k = 0; k < classes; k++)
            {
                double noise = prng.NextGaussian();
                logits[k] = (k == Label ? strength : 0.0) + noise;
            }
            Probabilities = Softmax(logits);
        }

        /// <summary>The non-conformity score of class k: 1 minus its probability. Small means "fits
        /// well".</summary>
        public double Score(int k) => 1.0 - Probabilities[k];
    }

    /// <summary>A sorted copy, smallest first, by insertion sort.</summary>
    public static double[] InOrder(IReadOnlyList<double> scores)
    {
        double[] ordered = scores.ToArray();
        for (int a = 1; a < ordered.Length; a++)
        {
            int b = a;
            while (b > 0 && ordered[b] < ordered[b - 1])
            {
                (ordered[b], ordered[b - 1]) = (ordered[b - 1], ordered[b]);
                b--;
            }
        }
        return ordered;
    }

    /// <summary>Which of the sorted calibration scores to use: the ⌈(count + 1)·target/100⌉-th smallest.
    /// The "+ 1" stands for the new example itself; without it the sets come out slightly too small.</summary>
    public static int RankNeeded(int count, int target) => ((count + 1) * target + 99) / 100;

    public static double ThresholdFrom(double[] ordered, int rank) =>
        rank <= ordered.Length ? ordered[rank - 1] : Everything;

    private static int Hundredths(double x) => (int)(x * 100.0 + 0.5);

    public static void Run(JsonElement input, Tracer t)
    {
        List<string> names = input.GetProperty("classes").EnumerateArray().Select(name => name.GetString()!).ToList();
        int classes = names.Count;
        int target = input.GetProperty("target").GetInt32();
        int count = input.GetProperty("calibration").GetInt32();
        int tests = input.GetProperty("test").GetInt32();
        int runs = input.GetProperty("runs").GetInt32();
        int shown = input.GetProperty("shown").GetInt32();
        int every = input.GetProperty("every").GetInt32();
        double strength = input.GetProperty("strength").GetDouble();
        double testStrength = input.GetProperty("test_strength").GetDouble();
        bool shifted = testStrength != strength;
        var prng = new Prng(input.GetProperty("seed").GetUInt64());
        t.Legend("active", "In the prediction set");
        t.Legend("target", "True class left out");
        t.Set("coverage asked for %", target);
        t.Set("calibration points", count);

        TracedGrid? table = null;
        TracedPlot? coverage = null;
        TracedPlot? sizes = null;
        TracedGrid? summary = null;
        int lowest = tests; // the fewest and the most test sets that any one run covered
        int highest = 0;
        int coveredOverall = 0;
        for (int attempt = 0; attempt < runs; attempt++)
        {
            // Calibrate: score every calibration example by its true class, and read off the threshold.
            var scores = new List<double>();
            for (int n = 0; n < count; n++)
            {
                var example = new Example(prng, classes, strength);
                scores.Add(example.Score(example.Label));
            }
            double[] ordered = InOrder(scores);
            int rank = RankNeeded(count, target);
            double threshold = ThresholdFrom(ordered, rank);
            if (attempt == 0)
            {
                TracedPlot ranks = t.Plot("calibration scores", ["sorted scores", "threshold"], "rank", "calibration score");
                for (int k = 0; k < count; k++)
                {
                    ranks.Add("sorted scores", k + 1, ordered[k]);
                }
                t.Set("rank needed", rank);
                if (rank <= count)
                {
                    ranks.Add("threshold", 1, threshold);
                    ranks.Add("threshold", count, threshold);
                    t.Set("threshold", threshold);
                    t.Note($"The calibration scores in order: the threshold is score number {rank} of {count}, so {rank} of the {count} fall at or below it");
                }
                else
                {
                    t.Note($"{count} calibration points are too few for {target}%: the rank needed, {rank}, is past the end, so every class has to go into every set");
                }
                table = t.Table("test points", [], [.. names, "set size"]);
                coverage = t.Plot("coverage", ["covered so far", "asked for"], "test points", "coverage %");
                sizes = t.Plot("set size", ["average set size"], "test points", "classes per set");
                coverage.Add("asked for", 0, target);
                coverage.Add("asked for", tests, target);
            }

            // Predict: a class goes into the set when its score is within the threshold.
            int covered = 0;
            int sizeTotal = 0;
            for (int j = 0; j < tests; j++)
            {
                var example = new Example(prng, classes, testStrength);
                int size = 0;
                bool holdsTruth = false;
                int row = -1;
                if (attempt == 0 && j < shown)
                {
                    row = table!.AddRow($"{j + 1} {names[example.Label]}");
                }
                for (int k = 0; k < classes; k++)
                {
                    bool inside = example.Score(k) <= threshold;
                    if (inside)
                    {
                        size++;
                        if (k == example.Label)
                        {
                            holdsTruth = true;
                        }
                    }
                    if (row >= 0)
                    {
                        table!.Set(row, k, Hundredths(example.Probabilities[k]));
                        if (inside)
                        {
                            table.Mark(row, k, "active");
                        }
                        else if (k == example.Label)
                        {
                            table.Mark(row, k, "target");
                        }
                    }
                }
                if (row >= 0)
                {
                    table!.Set(row, classes, size);
                }
                if (holdsTruth)
                {
                    covered++;
                }
                sizeTotal += size;
                if (attempt == 0 && ((j + 1) % every == 0 || j + 1 == tests))
                {
                    coverage!.Add("covered so far", j + 1, covered * 100.0 / (j + 1));
                    sizes!.Add("average set size", j + 1, (double)sizeTotal / (j + 1));
                }
            }

            if (covered < lowest)
            {
                lowest = covered;
            }
            if (covered > highest)
            {
                highest = covered;
            }
            coveredOverall += covered;
            if (attempt == 0)
            {
                t.Set("coverage %", covered * 100.0 / tests);
                t.Set("average set size", (double)sizeTotal / tests);
            }
            if (runs > 1)
            {
                if (attempt == 0)
                {
                    summary = t.Table("runs", [], ["threshold", "coverage %", "average set size"]);
                    t.Note($"That was one calibration set. {runs - 1} more runs follow, each with fresh calibration and test points");
                }
                int line = summary!.AddRow($"run {attempt + 1}");
                if (rank <= count)
                {
                    summary.SetReal(line, 0, threshold);
                }
                else
                {
                    summary.SetText(line, 0, "none");
                }
                summary.SetReal(line, 1, covered * 100.0 / tests);
                summary.SetReal(line, 2, (double)sizeTotal / tests);
                if (covered * 100 < target * tests)
                {
                    summary.Mark(line, 1, "target");
                }
            }
        }

        int total = tests * runs;
        bool met = coveredOverall * 100 >= target * total;
        if (runs > 1)
        {
            t.Set("coverage over all runs %", coveredOverall * 100.0 / total);
            t.Note($"Between {lowest} and {highest} of each run's {tests} test sets hold the true class: with {count} calibration points the threshold is partly luck");
        }
        if (met && runs > 1)
        {
            t.Note($"Over all the runs {coveredOverall} of the {total} test sets hold the true class; {target}% was asked for. The promise is about this average, not about any one run");
        }
        else if (met)
        {
            t.Note($"{coveredOverall} of the {total} test sets hold the true class; {target}% was asked for");
        }
        else if (shifted)
        {
            t.Note($"The test points are not like the calibration points, so the promise no longer applies: only {coveredOverall} of the {total} test sets hold the true class, short of {target}%");
        }
        else
        {
            t.Note($"{coveredOverall} of the {total} test sets hold the true class, below {target}%: the promise is an average over calibration sets, and a single test set can fall either side");
        }
    }
}
