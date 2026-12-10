// Matrix factorization: learn a few numbers per user and per item whose products reproduce the known ratings, then use them to fill the gaps.
//
// Each user u gets a vector p_u and each item i a vector q_i, both of length k. The predicted rating is the dot
// product p_u . q_i. Stochastic gradient descent visits the known ratings one at a time, in a random order
// each epoch, and nudges both vectors to shrink the error e = r - p_u . q_i, with a small penalty on their size
// so that they do not grow to fit noise:
//
//     p_u += rate * (e * q_i - penalty * p_u)        q_i += rate * (e * p_u - penalty * q_i)
//
// The gaps are never trained on. Their predictions come for free, from vectors shaped by the other ratings.
using System.Text.Json;
using Algoviz;

namespace Topics.MachineLearning;

public static class MatrixFactorization
{
    /// <summary>p_u . q_i, untraced.</summary>
    public static double Predict(TracedGrid users, TracedGrid items, int u, int i)
    {
        double total = 0.0;
        for (int f = 0; f < users.Cols; f++)
        {
            total += users.RealValue(u, f) * items.RealValue(i, f);
        }
        return total;
    }

    /// <summary>One update from one known rating; returns the error before it.</summary>
    public static double SgdStep(TracedGrid users, TracedGrid items, int u, int i, double rating, double rate, double penalty)
    {
        double error = rating - Predict(users, items, u, i);
        for (int f = 0; f < users.Cols; f++)
        {
            double p = users.RealValue(u, f);
            double q = items.RealValue(i, f);
            users.SetReal(u, f, p + rate * (error * q - penalty * p));
            items.SetReal(i, f, q + rate * (error * p - penalty * q));
        }
        return error;
    }

    private static double MeanSquaredError(TracedGrid users, TracedGrid items, List<(int U, int I, double Value)> known)
    {
        double total = 0.0;
        foreach ((int u, int i, double rating) in known)
        {
            double e = rating - Predict(users, items, u, i);
            total += e * e;
        }
        return total / known.Count;
    }

    /// <summary>Write the prediction into every cell that had no rating.</summary>
    private static void FillGaps(TracedGrid ratings, TracedGrid users, TracedGrid items, List<(int U, int I)> gaps)
    {
        foreach ((int u, int i) in gaps)
        {
            ratings.SetReal(u, i, Predict(users, items, u, i));
        }
    }

    /// <summary>
    /// Train on the known ratings for a number of epochs. The first epoch is shown in full; after that the error
    /// is plotted every epoch, and the tables are brought up to date every <paramref name="every"/> epochs and at the end.
    /// </summary>
    public static double Factorize(TracedGrid ratings, TracedGrid users, TracedGrid items, TracedPlot chart, Tracer t, Prng prng,
        int epochs, int every, double rate, double penalty)
    {
        var known = new List<(int U, int I, double Value)>();
        var gaps = new List<(int U, int I)>();
        for (int u = 0; u < ratings.Rows; u++)
        {
            for (int i = 0; i < ratings.Cols; i++)
            {
                if (ratings.Value(u, i) != 0)
                {
                    known.Add((u, i, ratings.RealValue(u, i)));
                }
                else
                {
                    gaps.Add((u, i));
                }
            }
        }
        foreach ((int u, int i) in gaps)
        {
            ratings.Mark(u, i, "frontier");
        }
        chart.Add("mean squared error", 0, MeanSquaredError(users, items, known));
        List<int> order = Enumerable.Range(0, known.Count).ToList();
        for (int epoch = 1; epoch <= epochs; epoch++)
        {
            if (epoch > 1)
            {
                t.Pause();
            }
            prng.Shuffle(order);
            foreach (int k in order)
            {
                (int u, int i, _) = known[k];
                double rating = ratings.GetReal(u, i);
                SgdStep(users, items, u, i, rating, rate, penalty);
            }
            t.Resume();
            double error = MeanSquaredError(users, items, known);
            chart.Add("mean squared error", epoch, error);
            if (epoch > 1 && epoch % every != 0 && epoch != epochs)
            {
                continue;
            }
            if (epoch > 1)
            {
                for (int u = 0; u < users.Rows; u++) // the tables were not shown changing while recording was paused
                {
                    for (int f = 0; f < users.Cols; f++)
                    {
                        users.SetReal(u, f, users.RealValue(u, f));
                    }
                }
                for (int i = 0; i < items.Rows; i++)
                {
                    for (int f = 0; f < items.Cols; f++)
                    {
                        items.SetReal(i, f, items.RealValue(i, f));
                    }
                }
            }
            t.Set("epoch", epoch);
            t.Set("mean squared error", error);
            FillGaps(ratings, users, items, gaps);
            if (epoch == 1 && epochs > 1)
            {
                t.Note($"Skipping ahead: the tables are shown again every {every} epochs");
            }
        }
        return MeanSquaredError(users, items, known);
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("frontier", "Predicted");
        string[] names = input.GetProperty("users").EnumerateArray().Select(n => n.GetString()!).ToArray();
        string[] titles = input.GetProperty("items").EnumerateArray().Select(n => n.GetString()!).ToArray();
        int k = input.GetProperty("factors").GetInt32();
        TracedGrid ratings = t.Grid("ratings", JsonSerializer.SerializeToElement(new
        {
            values = input.GetProperty("ratings"),
            row_labels = names,
            col_labels = titles,
        }));
        string[] factorLabels = Enumerable.Range(1, k).Select(f => $"f{f}").ToArray();
        var prng = new Prng(input.GetProperty("seed").GetUInt64());
        // Small random starting vectors, users first, then items.
        var start = new List<double[]>();
        for (int r = 0; r < names.Length + titles.Length; r++)
        {
            var row = new double[k];
            for (int f = 0; f < k; f++)
            {
                row[f] = 0.1 + 0.4 * prng.NextDouble();
            }
            start.Add(row);
        }
        TracedGrid users = t.Grid("users", JsonSerializer.SerializeToElement(new
        {
            values = start.Take(names.Length).ToArray(),
            row_labels = names,
            col_labels = factorLabels,
        }));
        TracedGrid items = t.Grid("items", JsonSerializer.SerializeToElement(new
        {
            values = start.Skip(names.Length).ToArray(),
            row_labels = titles,
            col_labels = factorLabels,
        }));
        TracedPlot chart = t.Plot("training", ["mean squared error"], "epoch", "mean squared error");
        Factorize(ratings, users, items, chart, t, prng, input.GetProperty("epochs").GetInt32(), input.GetProperty("every").GetInt32(),
            input.GetProperty("rate").GetDouble(), input.GetProperty("penalty").GetDouble());
    }
}
