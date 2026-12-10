// Gated recurrent unit: one GRU cell unrolled over a short sequence, with two gates deciding what to keep and what to replace.
//
// At every step the cell reads the input x and its previous state h, and computes three numbers, each from its
// own weights: the reset gate r and the update gate z (sigmoids, between 0 and 1) and a candidate n (tanh,
// between -1 and 1). The reset gate decides how much of the old state the candidate may see: n is computed
// from x and r * h. The new state is z * h + (1 - z) * n: keep a fraction z of the old state and fill the rest
// with the candidate. There is no separate memory as in an LSTM: the state h is both the memory and the output.
using System.Text.Json;
using Algoviz;

namespace Topics.MachineLearning;

public static class Gru
{
    private static readonly string[] Gates = ["reset", "update", "candidate"];
    private static readonly string[] Rows = ["x", "reset r", "update z", "r * h", "candidate n", "hidden h"];

    /// <summary>w_x * x + w_h * h + bias, with the weights read from row <paramref name="row"/>.</summary>
    private static double WeightedSum(TracedGrid weights, int row, double x, double h)
    {
        double wX = weights.GetReal(row, 0);
        double wH = weights.GetReal(row, 1);
        double bias = weights.GetReal(row, 2);
        return wX * x + wH * h + bias;
    }

    /// <summary>Step k of the sequence: from the input and the state before, the new state.</summary>
    public static double Step(TracedGrid weights, TracedGrid table, int k, double x, double h)
    {
        double r = Fmath.Sigmoid(WeightedSum(weights, 0, x, h));
        table.SetReal(1, k, r);
        double z = Fmath.Sigmoid(WeightedSum(weights, 1, x, h));
        table.SetReal(2, k, z);
        double seen = r * h; // the part of the old state the candidate is allowed to see
        table.SetReal(3, k, seen);
        double n = Fmath.Tanh(WeightedSum(weights, 2, x, seen));
        table.SetReal(4, k, n);
        h = z * h + (1.0 - z) * n; // keep a fraction z of the old state, take the rest from the candidate
        table.SetReal(5, k, h);
        return h;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        TracedGrid weights = t.Grid("weights", JsonSerializer.SerializeToElement(new
        {
            values = input.GetProperty("weights"),
            row_labels = Gates,
            col_labels = new[] { "w_x", "w_h", "bias" },
        }));
        // One column per step, and column 0 for the state before the first step. Row 0 holds the inputs.
        double[] xs = input.GetProperty("sequence").EnumerateArray().Select(x => x.GetDouble()).ToArray();
        int steps = xs.Length;
        var values = new List<double?[]> { xs.Select(x => (double?)x).Prepend(null).ToArray() };
        for (int r = 1; r < Rows.Length; r++)
        {
            values.Add(new double?[steps + 1]);
        }
        TracedGrid table = t.Grid("steps", JsonSerializer.SerializeToElement(new
        {
            values,
            row_labels = Rows,
            col_labels = Enumerable.Range(0, steps + 1).Select(k => k.ToString()).ToArray(),
        }));
        TracedPlot chart = t.Plot("state", ["hidden h", "update z"], "step", "value");
        double h = 0.0;
        table.SetReal(5, 0, h);
        chart.Add("hidden h", 0, h);
        for (int k = 1; k <= steps; k++)
        {
            double x = table.GetReal(0, k);
            h = Step(weights, table, k, x, h);
            chart.Add("hidden h", k, h);
            chart.Add("update z", k, table.RealValue(2, k));
        }
    }
}
