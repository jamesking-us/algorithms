// Self-attention: every token scores every other token, turns the scores into weights with a softmax, and takes the weighted mix of their values.
using System.Text.Json;
using Algoviz;

namespace Topics.MachineLearning;

public static class SelfAttention
{
    private const double Scale = 0.5; // 1 / √d for vectors of d = 4 numbers, so that scores do not grow with the length of the vectors

    private static void MarkRow(TracedGrid table, int row, string state)
    {
        for (int c = 0; c < table.Cols; c++)
        {
            table.Mark(row, c, state);
        }
    }

    /// <summary>
    /// Fill <paramref name="output"/> row by row: row i is the mix of the value rows, weighted by how well query i matches each key.
    /// With <paramref name="causal"/> a token may only look at itself and the tokens before it, as in a model that writes text.
    /// </summary>
    public static void Attention(TracedGrid queries, TracedGrid keys, TracedGrid values,
        TracedGrid scores, TracedGrid weights, TracedGrid output, Tracer t, bool causal)
    {
        int n = queries.Rows;
        int d = queries.Cols;
        for (int i = 0; i < n; i++)
        {
            MarkRow(queries, i, "active");
            int seen = causal ? i + 1 : n;

            // Scores: the dot product of query i with every key, scaled by 1/√d.
            for (int j = 0; j < n; j++)
            {
                if (j >= seen)
                {
                    scores.Mark(i, j, "rejected"); // a later token: masked out
                    weights.Mark(i, j, "rejected");
                    continue;
                }
                double dot = 0.0;
                for (int c = 0; c < d; c++)
                {
                    dot += queries.RealValue(i, c) * keys.RealValue(j, c);
                }
                scores.SetReal(i, j, dot * Scale);
            }

            // Softmax along the row. Subtracting the largest score first keeps exp from overflowing
            // and changes nothing else: the common factor cancels when the row is divided by its sum.
            double largest = scores.RealValue(i, 0);
            for (int j = 1; j < seen; j++)
            {
                largest = Math.Max(largest, scores.RealValue(i, j));
            }
            t.Set("largest score", largest);
            double total = 0.0;
            for (int j = 0; j < seen; j++)
            {
                double raised = Fmath.Exp(scores.GetReal(i, j) - largest);
                weights.SetReal(i, j, raised);
                total += raised;
            }
            t.Set("row sum", total);
            for (int j = 0; j < seen; j++)
            {
                weights.SetReal(i, j, weights.RealValue(i, j) / total);
            }

            // The output for token i: each value row times its weight, added up.
            for (int c = 0; c < d; c++)
            {
                double mixed = 0.0;
                for (int j = 0; j < seen; j++)
                {
                    mixed += weights.RealValue(i, j) * values.RealValue(j, c);
                }
                output.SetReal(i, c, mixed);
            }
            MarkRow(queries, i, "idle");
        }
        t.Set("largest score", null);
        t.Set("row sum", null);
    }

    private static List<string> Labels(JsonElement list) => list.EnumerateArray().Select(label => label.GetString()!).ToList();

    public static void Run(JsonElement input, Tracer t)
    {
        TracedGrid queries = t.Grid("queries", input.GetProperty("queries"));
        TracedGrid keys = t.Grid("keys", input.GetProperty("keys"));
        TracedGrid values = t.Grid("values", input.GetProperty("values"));
        List<string> tokens = Labels(input.GetProperty("queries").GetProperty("row_labels"));
        TracedGrid scores = t.Table("scores", tokens, tokens);
        TracedGrid weights = t.Table("weights", tokens, tokens);
        TracedGrid output = t.Table("output", tokens, Labels(input.GetProperty("values").GetProperty("col_labels")));
        bool causal = input.GetProperty("causal").GetBoolean();
        t.Set("causal", causal);
        Attention(queries, keys, values, scores, weights, output, t, causal);
    }
}
