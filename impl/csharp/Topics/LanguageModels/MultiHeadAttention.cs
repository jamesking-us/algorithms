// Causal multi-head attention: several attention heads read the same sentence side by side, each
// through its own query, key and value projections, so each can look for something different. The
// causal mask hides every later token from every head: a model that writes text must not see ahead.
//
// The projections are set by hand in the input so that each head's pattern is easy to name; a trained
// model learns its own, and they are rarely this tidy.
using System.Text.Json;
using Algoviz;

namespace Topics.LanguageModels;

public static class MultiHeadAttention
{
    public const int Attended = 25; // a weight of this many percent or more is highlighted

    /// <summary>One attention head: its name and its three projection matrices.</summary>
    public sealed record Head(string Name, double[][] Query, double[][] Key, double[][] Value);

    /// <summary>A projection matrix times an embedding.</summary>
    public static double[] Project(double[][] matrix, double[] vector)
    {
        double[] result = new double[matrix.Length];
        for (int r = 0; r < matrix.Length; r++)
        {
            double total = 0.0;
            for (int c = 0; c < vector.Length; c++)
            {
                total += matrix[r][c] * vector[c];
            }
            result[r] = total;
        }
        return result;
    }

    public static int Percent(double weight) => (int)Math.Floor(weight * 100.0 + 0.5);

    /// <summary>The value to two decimal places, for display.</summary>
    public static double Rounded(double value) => Math.Floor(value * 100.0 + 0.5) / 100.0;

    /// <summary>
    /// One head. Row i of the weights table says how much token i takes from each token; the result is
    /// the mix of the tokens' value vectors by those weights.
    /// </summary>
    public static double[][] Attend(double[][] x, Head head, bool causal, TracedGrid weights)
    {
        int n = x.Length;
        double[][] keys = x.Select(row => Project(head.Key, row)).ToArray();
        double[][] values = x.Select(row => Project(head.Value, row)).ToArray();
        double[][] mixed = new double[n][];
        for (int i = 0; i < n; i++)
        {
            double[] query = Project(head.Query, x[i]);
            int seen = causal ? i + 1 : n; // the causal mask: token i sees tokens 0..i only

            // Scores are dot products of the query with each visible key; a softmax turns them into weights.
            double[] scores = new double[seen];
            for (int j = 0; j < seen; j++)
            {
                double dot = 0.0;
                for (int c = 0; c < query.Length; c++)
                {
                    dot += query[c] * keys[j][c];
                }
                scores[j] = dot;
            }
            double largest = scores[0];
            foreach (double score in scores)
            {
                largest = Math.Max(largest, score);
            }
            double[] raised = scores.Select(score => Fmath.Exp(score - largest)).ToArray();
            double total = 0.0;
            foreach (double value in raised)
            {
                total += value;
            }

            double[] result = new double[values[0].Length];
            for (int j = 0; j < seen; j++)
            {
                double weight = raised[j] / total;
                weights.Set(i, j, Percent(weight));
                if (Percent(weight) >= Attended)
                {
                    weights.Mark(i, j, j > i ? "frontier" : "done");
                }
                for (int c = 0; c < result.Length; c++)
                {
                    result[c] += weight * values[j][c];
                }
            }
            for (int j = seen; j < n; j++)
            {
                weights.Mark(i, j, "rejected");
            }
            mixed[i] = result;
        }
        return mixed;
    }

    private static double[][] Matrix(JsonElement rows) =>
        rows.EnumerateArray().Select(row => row.EnumerateArray().Select(x => x.GetDouble()).ToArray()).ToArray();

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("done", $"Weight of {Attended}% or more");
        t.Legend("rejected", "Masked: a later token");
        t.Legend("frontier", "Looks at a later token");
        List<string> tokens = input.GetProperty("tokens").EnumerateArray().Select(token => token.GetString()!).ToList();
        int n = tokens.Count;
        double[][] x = Matrix(input.GetProperty("embeddings")); // one vector per token: its position and what kind of word it is
        List<Head> heads = input.GetProperty("heads").EnumerateArray()
            .Select(head => new Head(head.GetProperty("name").GetString()!, Matrix(head.GetProperty("query")),
                Matrix(head.GetProperty("key")), Matrix(head.GetProperty("value")))).ToList();
        bool causal = input.GetProperty("causal").GetBoolean();
        t.Set("causal mask", causal);
        var tables = new List<TracedGrid>();
        foreach (Head head in heads)
        {
            tables.Add(t.Table(head.Name, tokens, tokens));
        }
        var columns = new List<string>();
        for (int h = 0; h < heads.Count; h++)
        {
            for (int c = 0; c < heads[h].Value.Length; c++)
            {
                columns.Add($"{h + 1}.{c + 1}");
            }
        }
        TracedGrid output = t.Table("output", tokens, columns);

        // Every head works alone on the same embeddings; the layer's output puts their results side by side.
        int first = 0;
        for (int h = 0; h < heads.Count; h++)
        {
            t.Set("head", heads[h].Name);
            double[][] mixed = Attend(x, heads[h], causal, tables[h]);
            for (int i = 0; i < n; i++)
            {
                for (int c = 0; c < mixed[i].Length; c++)
                {
                    output.SetReal(i, first + c, Rounded(mixed[i][c]));
                }
            }
            first += heads[h].Value.Length;
        }
    }
}
