// Shapley values: sharing out one prediction among the features that produced it.
//
// The features are added to a baseline one at a time, in some order, and each is credited with the amount the
// model's output moves when it joins. That amount depends on the order, so it is averaged over every ordering
// (or, as an estimate, over a few orderings drawn at random). A feature that has not joined yet is "absent":
// the model is given its baseline value instead of its real one.
using System.Text.Json;
using Algoviz;

namespace Topics.MachineLearning;

public static class ShapleyValues
{
    /// <summary>Two contributions closer than this are treated as equal.</summary>
    public const double Same = 1e-9;

    /// <summary>A sum of products: output = bias + Σ weight·(the product of the inputs the term names).</summary>
    public sealed class Model
    {
        private readonly double _bias;
        private readonly double[] _weights;
        private readonly int[][] _members;

        public Model(JsonElement spec)
        {
            _bias = spec.GetProperty("bias").GetDouble();
            _weights = spec.GetProperty("terms").EnumerateArray().Select(term => term.GetProperty("weight").GetDouble()).ToArray();
            _members = spec.GetProperty("terms").EnumerateArray()
                .Select(term => term.GetProperty("of").EnumerateArray().Select(i => i.GetInt32()).ToArray())
                .ToArray();
        }

        public double Output(double[] x)
        {
            double total = _bias;
            for (int k = 0; k < _weights.Length; k++)
            {
                double product = _weights[k];
                foreach (int i in _members[k])
                {
                    product *= x[i];
                }
                total += product;
            }
            return total;
        }
    }

    private static bool Holds(int coalition, int feature) => ((coalition >> feature) & 1) == 1;

    /// <summary>The model's output with the coalition's features at their real values and the rest at the
    /// baseline. A coalition is a set of features, held as a bit mask: bit i is set when feature i has
    /// joined.</summary>
    public static double CoalitionOutput(Model model, double[] point, double[] baseline, int coalition)
    {
        double[] mixed = new double[point.Length];
        for (int i = 0; i < point.Length; i++)
        {
            mixed[i] = Holds(coalition, i) ? point[i] : baseline[i];
        }
        return model.Output(mixed);
    }

    public static string CoalitionName(List<string> names, int coalition)
    {
        var present = new List<string>();
        for (int i = 0; i < names.Count; i++)
        {
            if (Holds(coalition, i))
            {
                present.Add(names[i]);
            }
        }
        return present.Count > 0 ? string.Join("+", present) : "none";
    }

    public static string OrderingName(List<string> names, List<int> order) =>
        string.Join(", ", order.Select(i => names[i]));

    /// <summary>Rearranges `order` into the next ordering in dictionary order; false if it was the last
    /// one.</summary>
    public static bool NextOrdering(List<int> order)
    {
        int i = order.Count - 2;
        while (i >= 0 && order[i] > order[i + 1])
        {
            i--;
        }
        if (i < 0)
        {
            return false;
        }
        int j = order.Count - 1;
        while (order[j] < order[i])
        {
            j--;
        }
        (order[i], order[j]) = (order[j], order[i]);
        int lo = i + 1;
        int hi = order.Count - 1;
        while (lo < hi)
        {
            (order[lo], order[hi]) = (order[hi], order[lo]);
            lo++;
            hi--;
        }
        return true;
    }

    /// <summary>What each feature adds when the features join in this order, indexed by feature.</summary>
    public static double[] Contributions(double[] outputs, List<int> order)
    {
        double[] gains = new double[order.Count];
        int coalition = 0;
        foreach (int feature in order)
        {
            int joined = coalition | (1 << feature);
            gains[feature] = outputs[joined] - outputs[coalition];
            coalition = joined;
        }
        return gains;
    }

    /// <summary>The Shapley values: each feature's contribution averaged over every ordering.</summary>
    public static double[] ExactValues(double[] outputs, int count)
    {
        double[] totals = new double[count];
        List<int> order = Enumerable.Range(0, count).ToList();
        int orderings = 0;
        do
        {
            double[] gains = Contributions(outputs, order);
            for (int i = 0; i < count; i++)
            {
                totals[i] += gains[i];
            }
            orderings++;
        } while (NextOrdering(order));
        for (int i = 0; i < count; i++)
        {
            totals[i] /= orderings;
        }
        return totals;
    }

    /// <summary>Whether a and b always add the same amount to any coalition that holds neither of them.</summary>
    public static bool Interchangeable(double[] outputs, int count, int a, int b)
    {
        for (int coalition = 0; coalition < (1 << count); coalition++)
        {
            if (Holds(coalition, a) || Holds(coalition, b))
            {
                continue;
            }
            if (Math.Abs(outputs[coalition | (1 << a)] - outputs[coalition | (1 << b)]) > Same)
            {
                return false;
            }
        }
        return true;
    }

    /// <summary>The traced part: orderings are walked one at a time and the running averages kept.</summary>
    private sealed class Walk(Tracer t, List<string> names, double[] outputs, TracedGrid coalitions)
    {
        private readonly TracedGrid _orderings = t.Table("orderings", [], names);
        private readonly TracedPlot _chart = t.Plot("running average", names, "orderings so far", "average contribution");
        private readonly double[] _totals = new double[names.Count];
        private double[] _first = [];

        public int Seen { get; private set; }
        public bool OrderMatters { get; private set; }

        /// <summary>Adds the features in this order, crediting each with the change in output as it
        /// joins.</summary>
        public void Take(List<int> order)
        {
            int row = _orderings.AddRow(OrderingName(names, order));
            double[] gains = Contributions(outputs, order);
            int coalition = 0;
            foreach (int feature in order)
            {
                coalition |= 1 << feature;
                coalitions.Mark(coalition, 0, "active");
                _orderings.SetReal(row, feature, gains[feature]);
            }
            coalition = 0;
            foreach (int feature in order)
            {
                coalition |= 1 << feature;
                coalitions.Mark(coalition, 0, "idle");
            }
            if (Seen == 0)
            {
                _first = gains;
            }
            Seen++;
            for (int i = 0; i < names.Count; i++)
            {
                if (Math.Abs(gains[i] - _first[i]) > Same)
                {
                    OrderMatters = true;
                }
                _totals[i] += gains[i];
                _chart.Add(names[i], Seen, _totals[i] / Seen);
            }
            t.Set("orderings", Seen);
        }

        public double[] Averages() => _totals.Select(total => total / Seen).ToArray();
    }

    public static void Run(JsonElement input, Tracer t)
    {
        List<string> names = input.GetProperty("features").EnumerateArray().Select(name => name.GetString()!).ToList();
        int count = names.Count;
        double[] point = input.GetProperty("point").EnumerateArray().Select(v => v.GetDouble()).ToArray();
        double[] baseline = input.GetProperty("baseline").EnumerateArray().Select(v => v.GetDouble()).ToArray();
        var model = new Model(input.GetProperty("model"));
        int samples = input.GetProperty("samples").GetInt32();
        t.Legend("active", "Coalitions this ordering passes through");
        t.Legend("done", "Interchangeable features");
        t.Legend("target", "Furthest from the exact value");

        string[] columns = samples > 0
            ? ["value here", "baseline", "estimate", "exact"]
            : ["value here", "baseline", "Shapley value"];
        TracedGrid features = t.Table("features", names, columns);
        for (int i = 0; i < count; i++)
        {
            features.SetReal(i, 0, point[i]);
            features.SetReal(i, 1, baseline[i]);
        }

        // The model is run once for every coalition: members at their real values, the rest at the baseline.
        List<string> coalitionNames = Enumerable.Range(0, 1 << count).Select(c => CoalitionName(names, c)).ToList();
        TracedGrid coalitions = t.Table("coalitions", coalitionNames, ["model output"]);
        double[] outputs = new double[1 << count];
        for (int coalition = 0; coalition < outputs.Length; coalition++)
        {
            outputs[coalition] = CoalitionOutput(model, point, baseline, coalition);
            coalitions.SetReal(coalition, 0, outputs[coalition]);
        }
        double gap = outputs[^1] - outputs[0];
        t.Set("baseline output", outputs[0]);
        t.Set("prediction", outputs[^1]);
        t.Set("prediction - baseline output", gap);
        t.Note("Each ordering adds the features to the baseline one at a time; a feature is credited with the change in output when it joins");

        var walk = new Walk(t, names, outputs, coalitions);
        if (samples > 0)
        {
            var prng = new Prng(input.GetProperty("seed").GetUInt64());
            for (int n = 0; n < samples; n++)
            {
                List<int> order = Enumerable.Range(0, count).ToList();
                prng.Shuffle(order);
                walk.Take(order);
            }
        }
        else
        {
            List<int> order = Enumerable.Range(0, count).ToList();
            do
            {
                walk.Take(order);
            } while (NextOrdering(order));
        }

        double[] values = walk.Averages();
        double total = 0.0;
        for (int i = 0; i < count; i++)
        {
            features.SetReal(i, 2, values[i]);
            total += values[i];
        }
        t.Set("sum of values", total);

        if (samples > 0)
        {
            double[] exact = ExactValues(outputs, count);
            int worst = 0;
            for (int i = 0; i < count; i++)
            {
                features.SetReal(i, 3, exact[i]);
                if (Math.Abs(values[i] - exact[i]) > Math.Abs(values[worst] - exact[worst]))
                {
                    worst = i;
                }
            }
            double error = Math.Abs(values[worst] - exact[worst]);
            t.Set("largest error", error);
            if (error > Same)
            {
                features.Mark(worst, 2, "target");
                t.Note($"{samples} sampled orderings still add up to the gap exactly, because every single ordering does; the split between features is what is off, most for {names[worst]}");
            }
            else
            {
                t.Note($"{samples} sampled orderings happen to give the exact values here");
            }
            return;
        }

        bool twins = false;
        for (int a = 0; a < count; a++)
        {
            for (int b = a + 1; b < count; b++)
            {
                if (Interchangeable(outputs, count, a, b) && Math.Abs(values[a]) > Same)
                {
                    features.Mark(a, 2, "done");
                    features.Mark(b, 2, "done");
                    twins = true;
                    t.Note($"{names[a]} and {names[b]} add the same amount to every coalition that has neither, so they get equal credit");
                }
            }
        }
        if (!walk.OrderMatters)
        {
            t.Note("Every ordering gives each feature the same contribution: with no interactions in the model, order does not matter");
        }
        else if (!twins)
        {
            t.Note($"What a feature adds depends on who joined before it; its Shapley value is the average over all {walk.Seen} orderings");
        }
        if (Math.Abs(total - gap) <= Same)
        {
            t.Note("The values add up to the prediction minus the baseline output: nothing is left over and nothing is counted twice");
        }
    }
}
