// Sampling the next token: temperature reshapes the probabilities, top-k and top-p cut off the unlikely tail, and a random draw picks one.
using System.Text.Json;
using Algoviz;

namespace Topics.LanguageModels;

public static class TemperatureSampling
{
    // The colours of the outlines drawn for the temperatures being compared.
    private static readonly string[] Colours = ["tree", "pivot", "target", "visited"];

    /// <summary>The number to two decimal places without trailing zeros, written the same way in every language.</summary>
    public static string Decimal(double value)
    {
        long hundredths = (long)Math.Floor(Math.Abs(value) * 100.0 + 0.5);
        string text = (hundredths / 100).ToString();
        if (hundredths % 100 != 0)
        {
            text += "." + (hundredths % 100 / 10);
            if (hundredths % 10 != 0)
            {
                text += hundredths % 10;
            }
        }
        return value < 0.0 && hundredths > 0 ? "-" + text : text;
    }

    /// <summary>Probabilities in proportion to e^(score / temperature). At temperature 0 the top score takes everything.</summary>
    public static double[] Softmax(double[] scores, double temperature)
    {
        int top = 0;
        for (int i = 1; i < scores.Length; i++)
        {
            if (scores[i] > scores[top])
            {
                top = i;
            }
        }
        if (temperature <= 0.0)
        {
            return scores.Select((_, i) => i == top ? 1.0 : 0.0).ToArray();
        }
        // Subtracting the largest score first keeps exp from overflowing; the common factor cancels in the division.
        return Renormalise(scores.Select(score => Fmath.Exp((score - scores[top]) / temperature)).ToArray());
    }

    /// <summary>The tokens that still have a chance, most likely first; equally likely ones in table order.</summary>
    public static List<int> Ranked(double[] p)
    {
        var order = new List<int>();
        for (int i = 0; i < p.Length; i++)
        {
            if (p[i] > 0.0)
            {
                int at = order.Count;
                while (at > 0 && p[order[at - 1]] < p[i])
                {
                    at--;
                }
                order.Insert(at, i);
            }
        }
        return order;
    }

    /// <summary>Keep only the k most likely tokens.</summary>
    public static double[] TopK(double[] p, int k)
    {
        double[] kept = new double[p.Length];
        foreach (int i in Ranked(p).Take(k))
        {
            kept[i] = p[i];
        }
        return Renormalise(kept);
    }

    /// <summary>Keep the smallest set of most likely tokens whose probabilities add up to at least `mass` (the nucleus).</summary>
    public static double[] TopP(double[] p, double mass)
    {
        double[] kept = new double[p.Length];
        double total = 0.0;
        foreach (int i in Ranked(p))
        {
            kept[i] = p[i];
            total += p[i];
            if (total >= mass)
            {
                break;
            }
        }
        return Renormalise(kept);
    }

    /// <summary>Scale what is left so that it adds up to 1 again.</summary>
    public static double[] Renormalise(double[] p)
    {
        double total = 0.0;
        foreach (double value in p)
        {
            total += value;
        }
        return p.Select(value => value / total).ToArray();
    }

    /// <summary>The token whose slice of the line from 0 to 1 holds `draw`: slices are laid end to end in table order.</summary>
    public static int Pick(double[] p, double draw)
    {
        int chosen = -1;
        double cumulative = 0.0;
        for (int i = 0; i < p.Length; i++)
        {
            if (p[i] > 0.0)
            {
                cumulative += p[i];
                chosen = i;
                if (draw < cumulative)
                {
                    break;
                }
            }
        }
        return chosen;
    }

    /// <summary>The probabilities as the outline of a bar chart: bar i stands on the stretch from i to i + 1.</summary>
    public static List<(double X, double Y)> Outline(double[] p)
    {
        var line = new List<(double X, double Y)> { (0.0, 0.0) };
        for (int i = 0; i < p.Length; i++)
        {
            line.Add((i, p[i]));
            line.Add((i + 1, p[i]));
        }
        line.Add((p.Length, 0.0));
        return line;
    }

    /// <summary>Add a row to the table for a distribution; a token that was cut off gets no number.</summary>
    private static void Show(TracedGrid table, string label, double[] p)
    {
        int row = table.AddRow(label);
        for (int i = 0; i < p.Length; i++)
        {
            if (p[i] > 0.0)
            {
                table.SetReal(row, i, p[i]);
            }
        }
    }

    /// <summary>Mark the tokens that a cut-off removed.</summary>
    private static void Cut(TracedPlane plane, List<int> dots, double[] before, double[] after)
    {
        List<int> gone = dots.Where((_, i) => before[i] > 0.0 && after[i] == 0.0).ToList();
        if (gone.Count > 0)
        {
            plane.MarkAll(gone, "rejected");
        }
    }

    public static void Run(JsonElement input, Tracer t)
    {
        TracedGrid table = t.Grid("scores", input.GetProperty("scores"));
        List<string> tokens =
            input.GetProperty("scores").GetProperty("col_labels").EnumerateArray().Select(label => label.GetString()!).ToList();
        int n = tokens.Count;
        double[] scores = Enumerable.Range(0, n).Select(i => table.RealValue(0, i)).ToArray();
        TracedPlane plane = t.Plane("distribution", input.GetProperty("plane"));
        var dots = new List<int>();
        for (int i = 0; i < n; i++)
        {
            dots.Add(plane.Add(i + 0.5, 0.0, tokens[i]));
        }
        t.Legend("path", "Sampled from");
        t.Legend("rejected", "Cut off");

        // The same scores at several temperatures: low sharpens the distribution, high flattens it.
        List<double> compared = input.GetProperty("compare").EnumerateArray().Select(value => value.GetDouble()).ToList();
        double[] p;
        for (int c = 0; c < compared.Count; c++)
        {
            string name = "T = " + Decimal(compared[c]);
            t.Legend(Colours[c % Colours.Length], name);
            p = Softmax(scores, compared[c]);
            Show(table, name, p);
            plane.Path(name, Outline(p), state: Colours[c % Colours.Length]);
        }

        // The distribution to draw from: the chosen temperature, then the cut-offs.
        double temperature = input.GetProperty("temperature").GetDouble();
        t.Set("temperature", temperature);
        p = Softmax(scores, temperature);
        if (!compared.Contains(temperature))
        {
            Show(table, "T = " + Decimal(temperature), p);
        }
        plane.Path("sampled from", Outline(p), state: "path");
        int k = input.GetProperty("top_k").GetInt32();
        if (0 < k && k < n)
        {
            t.Set("top-k", k);
            double[] kept = TopK(p, k);
            Cut(plane, dots, p, kept);
            p = kept;
            Show(table, "top-k " + k, p);
            plane.Path("sampled from", Outline(p), state: "path");
        }
        double mass = input.GetProperty("top_p").GetDouble();
        if (mass < 1.0)
        {
            t.Set("top-p", mass);
            double[] kept = TopP(p, mass);
            Cut(plane, dots, p, kept);
            p = kept;
            Show(table, "top-p " + Decimal(mass), p);
            plane.Path("sampled from", Outline(p), state: "path");
        }

        // The same prompt, sampled again and again.
        int draws = input.GetProperty("draws").GetInt32();
        if (draws == 0)
        {
            return;
        }
        var prng = new Prng(input.GetProperty("seed").GetUInt64());
        TracedGrid outputs = t.Table("outputs", ["token"], Enumerable.Range(1, draws).Select(d => d.ToString()).ToList());
        int tally = table.AddRow("times drawn");
        int[] counts = new int[n];
        for (int d = 0; d < draws; d++)
        {
            double draw = prng.NextDouble();
            t.Set("draw", draw);
            int chosen = Pick(p, draw);
            plane.Probe(dots[chosen]);
            counts[chosen] += 1;
            table.Set(tally, chosen, counts[chosen]);
            outputs.SetText(0, d, tokens[chosen]);
        }
        int different = counts.Count(count => count > 0);
        t.Note($"{draws} draws from the same scores gave {different} different token" + (different == 1 ? "" : "s"));
    }
}
