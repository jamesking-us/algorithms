// Naive Bayes: classify by counting how often each feature value occurs with each class, then multiplying.
using System.Text.Json;
using Algoviz;

namespace Topics.MachineLearning;

public static class NaiveBayes
{
    /// <summary>
    /// Where the counts live. Row 0 of the table counts the examples of each class; feature f's value v
    /// has the row <c>FirstRow[f] + v</c>, counting the examples of each class that had it.
    /// </summary>
    /// <param name="FirstRow">The row of each feature's first value.</param>
    /// <param name="Choices">How many different values each feature can take.</param>
    /// <param name="Smoothing">Added to every count, so that nothing unseen is impossible.</param>
    public sealed record Layout(List<int> FirstRow, List<int> Choices, int Smoothing);

    /// <summary>Training is only counting: add one example to the table.</summary>
    public static void Learn(TracedGrid counts, Layout layout, List<int> example, int label)
    {
        counts.Set(0, label, counts.Value(0, label) + 1);
        for (int f = 0; f < example.Count; f++)
        {
            int row = layout.FirstRow[f] + example[f];
            counts.Set(row, label, counts.Value(row, label) + 1);
        }
    }

    /// <summary>
    /// log P(class) plus log P(value | class) for each of the query's values. Null if one of them is zero.
    /// Adding logarithms is multiplying probabilities, without the product shrinking until it underflows.
    /// </summary>
    public static double? LogScore(TracedGrid counts, Tracer t, Layout layout, List<int> query, int c, string name)
    {
        int examples = 0;
        for (int k = 0; k < counts.Cols; k++)
        {
            examples += counts.Value(0, k);
        }
        int inClass = counts.Get(0, c);
        if (inClass == 0)
        {
            return null;
        }
        double score = Fmath.Log((double)inClass / examples); // the prior: how common the class is
        t.Set(name, score);
        for (int f = 0; f < query.Count; f++)
        {
            int seen = counts.Get(layout.FirstRow[f] + query[f], c);
            if (seen + layout.Smoothing == 0)
            {
                return null;
            }
            double likelihood = (double)(seen + layout.Smoothing) / (inClass + layout.Smoothing * layout.Choices[f]);
            t.Set("likelihood", likelihood);
            score += Fmath.Log(likelihood);
            t.Set(name, score);
        }
        return score;
    }

    /// <summary>Turn log scores into probabilities that add up to 1. All zero if every class was ruled out.</summary>
    public static List<double> Probabilities(List<double?> scores)
    {
        double? top = null;
        foreach (double? score in scores)
        {
            if (score is not null && (top is null || score > top))
            {
                top = score;
            }
        }
        // Subtracting the largest score first keeps exp away from underflow; the ratios do not change.
        var weights = new List<double>();
        double total = 0.0;
        foreach (double? score in scores)
        {
            double weight = score is double known && top is double highest ? Fmath.Exp(known - highest) : 0.0;
            weights.Add(weight);
            total += weight;
        }
        return weights.Select(weight => total > 0.0 ? weight / total : 0.0).ToList();
    }

    /// <summary>The class with the highest score, the earlier of two equal ones, or -1 if every class is ruled out.</summary>
    public static int Classify(TracedGrid counts, Tracer t, Layout layout, List<int> query, List<string> classes)
    {
        var scores = new List<double?>();
        int best = -1;
        for (int c = 0; c < classes.Count; c++)
        {
            double? score = LogScore(counts, t, layout, query, c, "log score for " + classes[c]);
            if (score is null)
            {
                t.Set("log score for " + classes[c], "ruled out by a zero");
            }
            else if (best < 0 || score > scores[best])
            {
                best = c;
            }
            scores.Add(score);
        }
        List<double> shares = Probabilities(scores);
        for (int c = 0; c < classes.Count; c++)
        {
            t.Set("P(" + classes[c] + ")", shares[c]);
        }
        return best;
    }

    private static List<string> Strings(JsonElement list) => list.EnumerateArray().Select(word => word.GetString()!).ToList();

    public static void Run(JsonElement input, Tracer t)
    {
        List<string> classes = Strings(input.GetProperty("classes"));
        var values = new List<List<string>>();
        var rowLabels = new List<string> { "all" };
        var layout = new Layout([], [], input.GetProperty("smoothing").GetInt32());
        foreach (JsonElement feature in input.GetProperty("features").EnumerateArray())
        {
            values.Add(Strings(feature.GetProperty("values")));
            layout.FirstRow.Add(rowLabels.Count);
            layout.Choices.Add(values[^1].Count);
            rowLabels.AddRange(values[^1]);
        }
        TracedGrid counts = t.Table("counts", rowLabels, classes);
        t.Set("smoothing", layout.Smoothing);

        t.Note("Count the examples: how often does each value occur with each class?");
        int number = 0;
        foreach (JsonElement item in input.GetProperty("examples").EnumerateArray())
        {
            List<string> words = Strings(item);
            List<int> example = values.Select((choices, f) => choices.IndexOf(words[f])).ToList();
            int label = classes.IndexOf(words[values.Count]);
            number++;
            t.Note("Example " + number + " (" + classes[label] + "): " + string.Join(", ", words.Take(values.Count)));
            Learn(counts, layout, example, label);
        }
        // Write down the combinations that never occurred: the zeros are what smoothing is for.
        for (int row = 0; row < counts.Rows; row++)
        {
            for (int c = 0; c < counts.Cols; c++)
            {
                if (counts.Value(row, c) == 0)
                {
                    counts.Set(row, c, 0);
                }
            }
        }

        int answered = -1;
        foreach (JsonElement item in input.GetProperty("queries").EnumerateArray())
        {
            List<string> words = Strings(item);
            List<int> query = values.Select((choices, f) => choices.IndexOf(words[f])).ToList();
            if (answered >= 0)
            {
                counts.Mark(0, answered, "idle");
            }
            t.Note("Classify: " + string.Join(", ", words));
            answered = Classify(counts, t, layout, query, classes);
            t.Set("answer", answered >= 0 ? classes[answered] : "none");
            if (answered >= 0)
            {
                counts.Mark(0, answered, "done");
            }
        }
    }
}
