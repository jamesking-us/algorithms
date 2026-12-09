// LSTM: one long short-term memory cell unrolled over a short sequence, with its gates deciding what to forget, write and show.
//
// At every step the cell reads the input x and its own previous output h, and computes four numbers, each
// from its own weights: the forget gate f, the input gate i and the output gate o (sigmoids, between 0 and 1)
// and a candidate value g (tanh, between -1 and 1). The memory c is then f * c + i * g: keep a fraction f of
// what was there and write a fraction i of the candidate. The output is h = o * tanh(c). Because c is carried
// forward by multiplication with f alone, it can hold a value unchanged for as long as f stays near 1.
using System.Text.Json;
using Algoviz;

namespace Topics.MachineLearning;

public static class Lstm
{
    private static readonly string[] Gates = ["forget", "input", "candidate", "output"];
    private static readonly string[] Rows = ["x", "forget f", "input i", "candidate g", "output o", "cell c", "hidden h"];

    /// <summary>The weighted sum for one gate: w_x * x + w_h * h + bias, with the weights read from row <paramref name="row"/>.</summary>
    private static double Gate(TracedGrid weights, int row, double x, double h)
    {
        double wX = weights.GetReal(row, 0);
        double wH = weights.GetReal(row, 1);
        double bias = weights.GetReal(row, 2);
        return wX * x + wH * h + bias;
    }

    /// <summary>Step k of the sequence: from the input and the state before, the new cell state and output.</summary>
    public static (double C, double H) Step(TracedGrid weights, TracedGrid table, int k, double x, double c, double h)
    {
        double f = Fmath.Sigmoid(Gate(weights, 0, x, h));
        table.SetReal(1, k, f);
        double i = Fmath.Sigmoid(Gate(weights, 1, x, h));
        table.SetReal(2, k, i);
        double g = Fmath.Tanh(Gate(weights, 2, x, h));
        table.SetReal(3, k, g);
        double o = Fmath.Sigmoid(Gate(weights, 3, x, h));
        table.SetReal(4, k, o);
        c = f * c + i * g; // keep part of the old memory, write part of the candidate
        table.SetReal(5, k, c);
        h = o * Fmath.Tanh(c); // show part of the memory
        table.SetReal(6, k, h);
        return (c, h);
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
        TracedPlot chart = t.Plot("state", ["cell c", "hidden h"], "step", "value");
        double c = 0.0;
        double h = 0.0;
        table.SetReal(5, 0, c);
        table.SetReal(6, 0, h);
        chart.Add("cell c", 0, c);
        chart.Add("hidden h", 0, h);
        for (int k = 1; k <= steps; k++)
        {
            double x = table.GetReal(0, k);
            (c, h) = Step(weights, table, k, x, c, h);
            chart.Add("cell c", k, c);
            chart.Add("hidden h", k, h);
        }
    }
}
