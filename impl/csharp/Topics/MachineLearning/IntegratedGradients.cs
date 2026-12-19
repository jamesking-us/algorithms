// Integrated gradients: credit each input feature with its share of the change in a model's output.
//
// The plain gradient says how the output moves for a tiny change at the input itself, and says nothing when the
// model is saturated there. Integrated gradients walks a straight line from a baseline input to the real one, takes
// the gradient at m points along it, and credits feature i with (x_i - baseline_i) times the average gradient: a
// Riemann sum for the integral of the gradient along the path. The credits add up to f(x) - f(baseline).
using System.Text.Json;
using Algoviz;

namespace Topics.MachineLearning;

public static class IntegratedGradients
{
    /// <summary>f(x) = link(bias + Σ weight·(the product of the inputs the term names)), with the identity or the
    /// sigmoid as the link. Small enough that its gradient can be written out by hand.</summary>
    public sealed class Model
    {
        private readonly double _bias;
        private readonly double[] _weights;
        private readonly int[][] _members;
        private readonly bool _sigmoid;

        public Model(JsonElement spec)
        {
            _bias = spec.GetProperty("bias").GetDouble();
            _weights = spec.GetProperty("terms").EnumerateArray().Select(term => term.GetProperty("weight").GetDouble()).ToArray();
            _members = spec.GetProperty("terms").EnumerateArray()
                .Select(term => term.GetProperty("of").EnumerateArray().Select(i => i.GetInt32()).ToArray())
                .ToArray();
            _sigmoid = spec.GetProperty("link").GetString() == "sigmoid";
        }

        public double Inner(double[] x)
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

        public double Output(double[] x)
        {
            double z = Inner(x);
            return _sigmoid ? Fmath.Sigmoid(z) : z;
        }

        /// <summary>∂f/∂x_i for every feature: the chain rule through the link, then each term's other
        /// factors.</summary>
        public double[] Gradient(double[] x)
        {
            var slopes = new double[x.Length];
            for (int k = 0; k < _weights.Length; k++)
            {
                foreach (int i in _members[k])
                {
                    double product = _weights[k];
                    foreach (int other in _members[k])
                    {
                        if (other != i)
                        {
                            product *= x[other];
                        }
                    }
                    slopes[i] += product;
                }
            }
            if (_sigmoid)
            {
                double s = Fmath.Sigmoid(Inner(x));
                for (int i = 0; i < x.Length; i++)
                {
                    slopes[i] *= s * (1.0 - s);
                }
            }
            return slopes;
        }
    }

    /// <summary>A non-negative number as text with three decimals, the same in every language.</summary>
    public static string ThreePlaces(double x)
    {
        int thousandths = (int)(x * 1000.0 + 0.5);
        return $"{thousandths / 1000}.{thousandths / 100 % 10}{thousandths / 10 % 10}{thousandths % 10}";
    }

    public static long Factorial(int n)
    {
        long result = 1;
        for (int k = 2; k <= n; k++)
        {
            result *= k;
        }
        return result;
    }

    /// <summary>Exact Shapley values against the same baseline, by the weighted sum over coalitions, for
    /// comparison.</summary>
    public static double[] Shapley(Model model, double[] point, double[] baseline)
    {
        int n = point.Length;
        var outputs = new double[1 << n];
        for (int coalition = 0; coalition < (1 << n); coalition++)
        {
            var mixed = new double[n];
            for (int i = 0; i < n; i++)
            {
                mixed[i] = ((coalition >> i) & 1) == 1 ? point[i] : baseline[i];
            }
            outputs[coalition] = model.Output(mixed);
        }
        var values = new double[n];
        for (int i = 0; i < n; i++)
        {
            for (int coalition = 0; coalition < (1 << n); coalition++)
            {
                if (((coalition >> i) & 1) == 1)
                {
                    continue;
                }
                int size = 0;
                for (int j = 0; j < n; j++)
                {
                    size += (coalition >> j) & 1;
                }
                double share = (double)(Factorial(size) * Factorial(n - size - 1)) / Factorial(n);
                values[i] += share * (outputs[coalition | (1 << i)] - outputs[coalition]);
            }
        }
        return values;
    }

    /// <summary>The midpoint rule: the gradient at the middle of each of m equal pieces of the path, alpha =
    /// 0.5/m, 1.5/m, ..., (m - 0.5)/m of the way from the baseline to the input.</summary>
    public static double[] Attribute(Model model, double[] point, double[] baseline, int steps, List<string> names,
        TracedPlot path, string pathSeries, TracedPlot soFar)
    {
        int n = point.Length;
        var sums = new double[n];
        for (int k = 1; k <= steps; k++)
        {
            double alpha = (k - 0.5) / steps;
            var between = new double[n];
            for (int i = 0; i < n; i++)
            {
                between[i] = baseline[i] + alpha * (point[i] - baseline[i]);
            }
            double[] slopes = model.Gradient(between);
            path.Add(pathSeries, alpha, model.Output(between));
            for (int i = 0; i < n; i++)
            {
                sums[i] += slopes[i];
                soFar.Add(names[i], alpha, (point[i] - baseline[i]) * sums[i] / steps);
            }
        }
        return Enumerable.Range(0, n).Select(i => (point[i] - baseline[i]) * sums[i] / steps).ToArray();
    }

    private static double Magnitude(double x) => x >= 0.0 ? x : -x;

    public static void Run(JsonElement input, Tracer t)
    {
        List<string> names = input.GetProperty("features").EnumerateArray().Select(name => name.GetString()!).ToList();
        int n = names.Count;
        var model = new Model(input.GetProperty("model"));
        double[] point = input.GetProperty("point").EnumerateArray().Select(v => v.GetDouble()).ToArray();
        List<JsonElement> baselines = input.GetProperty("baselines").EnumerateArray().ToList();
        int steps = input.GetProperty("steps").GetInt32();
        t.Legend("target", "Gradient near zero, feature still matters");

        var columns = new List<string> { "input", "gradient", "grad x input" };
        foreach (JsonElement b in baselines)
        {
            string label = b.GetProperty("name").GetString()!;
            columns.AddRange([$"baseline {label}", $"IG from {label}", $"Shapley from {label}"]);
        }
        TracedGrid table = t.Table("features", names, columns);
        double[] slopes = model.Gradient(point);
        double plain = 0.0;
        for (int i = 0; i < n; i++)
        {
            table.SetReal(i, 0, point[i]);
            table.SetReal(i, 1, slopes[i]);
            table.SetReal(i, 2, slopes[i] * point[i]);
            plain += slopes[i] * point[i];
        }
        t.Set("sum of grad x input", plain);
        double prediction = model.Output(point);
        t.Set("f(input)", prediction);

        TracedPlot path = t.Plot("along the path",
            baselines.Select(b => $"from {b.GetProperty("name").GetString()}"), "alpha", "model output");
        path.Reference("f(input)", prediction);
        t.Note($"Gradient times input uses the slope at the input alone. Integrated gradients averages the slope at {steps} points on the straight path from a baseline");

        for (int c = 0; c < baselines.Count; c++)
        {
            double[] baseline = baselines[c].GetProperty("values").EnumerateArray().Select(v => v.GetDouble()).ToArray();
            string name = baselines[c].GetProperty("name").GetString()!;
            int column = 3 + 3 * c;
            for (int i = 0; i < n; i++)
            {
                table.SetReal(i, column, baseline[i]);
            }
            double start = model.Output(baseline);
            path.Reference($"f({name})", start);
            TracedPlot soFar = t.Plot($"attribution from {name}", names, "alpha", "attribution so far");
            double[] credits = Attribute(model, point, baseline, steps, names, path, $"from {name}", soFar);
            double[] values = Shapley(model, point, baseline);
            double total = 0.0;
            for (int i = 0; i < n; i++)
            {
                table.SetReal(i, column + 1, credits[i]);
                table.SetReal(i, column + 2, values[i]);
                total += credits[i];
            }
            double gap = prediction - start;
            t.Set($"f(input) - f({name})", gap);
            t.Set($"sum of IG from {name}", total);
            double error = total >= gap ? total - gap : gap - total;
            if (error <= 0.01 * Magnitude(gap) + 1e-9)
            {
                t.Note($"From {name}: the attributions add up to f(input) - f({name}), as completeness promises");
            }
            else
            {
                t.Note($"From {name}: the attributions miss f(input) - f({name}) by {ThreePlaces(error)}: {steps} steps are too few for this path");
            }
            int flat = 0;
            for (int i = 0; i < n; i++)
            {
                double change = slopes[i] * point[i];
                if (Magnitude(change) < 0.01 && Magnitude(credits[i]) >= 0.05)
                {
                    table.Mark(i, 2, "target");
                    table.Mark(i, column + 1, "target");
                    flat++;
                }
            }
            double miss = plain >= gap ? plain - gap : gap - plain;
            if (c == 0 && flat == 0 && miss > 0.01 * Magnitude(gap) + 1e-9)
            {
                t.Note($"Gradient times input adds up to something else than f(input) - f({name}): it carries no such guarantee");
            }
            if (flat > 0)
            {
                t.Note($"The model is saturated at the input: the gradient is almost flat there, so gradient times input gives {flat} of the {n} features almost no credit, though the path shows the output climbing as they move");
            }
        }
    }
}
