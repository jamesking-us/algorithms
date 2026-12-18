// Watermarking generated text with a green list: before each token is chosen, a hash of the token
// before it splits the vocabulary into a green and a red part, and green tokens get a bonus on their
// scores. A detector that knows the hash, but not the model, counts the green tokens of a text: far
// more of them than chance would give means the text carries the watermark.
//
// The "model" is a scripted table of scores, one column per step: no language model runs here.
using System.Text.Json;
using Algoviz;

namespace Topics.LanguageModels;

public static class OutputWatermarking
{
    private const uint FnvOffset = 2166136261;
    private const uint FnvPrime = 16777619;

    private const int Token = 0, Greens = 1; // the rows of the text table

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

    /// <summary>The 32-bit FNV-1a hash of the characters of the text.</summary>
    public static uint Fnv1a(string text)
    {
        uint h = FnvOffset;
        foreach (char ch in text)
        {
            h ^= ch;
            h = unchecked(h * FnvPrime);
        }
        return h;
    }

    /// <summary>Is the token on the green list that follows the previous one? The hash decides, so anyone with the key can tell.</summary>
    public static bool IsGreen(string key, string previous, string token, int greenPercent) =>
        Fnv1a(key + " " + previous + " " + token) % 100 < greenPercent;

    /// <summary>Newton's method: replace a guess r by the mean of r and x / r, again and again.</summary>
    public static double SquareRoot(double x)
    {
        if (x <= 0.0)
        {
            return 0.0;
        }
        double r = x > 1.0 ? x : 1.0;
        for (int i = 0; i < 40; i++)
        {
            r = (r + x / r) / 2.0;
        }
        return r;
    }

    /// <summary>How many standard deviations the green count lies above what unmarked text would give.</summary>
    public static double ZScore(int greens, int count, int greenPercent)
    {
        double share = greenPercent / 100.0;
        double expected = count * share;
        double deviation = SquareRoot(count * share * (1.0 - share));
        return (greens - expected) / deviation;
    }

    /// <summary>Pick the top-scoring token at every step. With a bias, green tokens score that much more.</summary>
    public static List<string> Generate(TracedGrid scores, IReadOnlyList<string> vocabulary, string key, string start,
        int bias, int greenPercent, TracedGrid shown, Tracer t)
    {
        var text = new List<string>();
        string previous = start;
        int changed = 0;
        for (int step = 0; step < scores.Cols; step++)
        {
            int best = -1;
            int bestScore = 0;
            int plain = 0;
            for (int v = 0; v < vocabulary.Count; v++)
            {
                int score = scores.Value(v, step);
                if (score > scores.Value(plain, step))
                {
                    plain = v;
                }
                if (bias > 0 && IsGreen(key, previous, vocabulary[v], greenPercent))
                {
                    scores.Mark(v, step, "visited");
                    score += bias;
                }
                if (best == -1 || score > bestScore)
                {
                    (best, bestScore) = (v, score);
                }
            }
            if (bias == 0)
            {
                scores.Mark(best, step, "path");
            }
            else if (IsGreen(key, previous, vocabulary[best], greenPercent))
            {
                scores.Mark(best, step, "done");
            }
            else
            {
                scores.Mark(best, step, "rejected");
            }
            if (best != plain)
            {
                changed++;
                t.Set("choices changed by the watermark", changed);
            }
            previous = vocabulary[best];
            text.Add(previous);
            shown.SetText(Token, step, previous);
        }
        return text;
    }

    /// <summary>Count the green tokens of a text and score the count. Needs the key and the text, not the model.</summary>
    public static (int Greens, double Z) Detect(List<string> text, string key, string start, int greenPercent,
        double threshold, TracedGrid shown, TracedPlot chart, Tracer t)
    {
        chart.Add("threshold", 1, threshold);
        chart.Add("threshold", Math.Max(text.Count, 2), threshold);
        int greens = 0;
        double z = 0.0;
        string previous = start;
        for (int i = 0; i < text.Count; i++)
        {
            bool green = IsGreen(key, previous, text[i], greenPercent);
            if (green)
            {
                greens++;
            }
            shown.Set(Greens, i, greens);
            shown.Mark(Greens, i, green ? "done" : "rejected");
            z = ZScore(greens, i + 1, greenPercent);
            chart.Add("z-score", i + 1, z);
            previous = text[i];
        }
        t.Set("green tokens", greens);
        t.Set("z-score", Decimal(z));
        return (greens, z);
    }

    private static List<string> Labels(JsonElement grid, string key) =>
        grid.GetProperty(key).EnumerateArray().Select(label => label.GetString()!).ToList();

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("visited", "On the green list");
        t.Legend("done", "Green token");
        t.Legend("rejected", "Red token");
        t.Legend("path", "Chosen, no watermark");
        t.Legend("frontier", "Swapped afterwards");
        TracedGrid scores = t.Grid("scores", input.GetProperty("scores"));
        List<string> vocabulary = Labels(input.GetProperty("scores"), "row_labels");
        string key = input.GetProperty("key").GetString()!;
        string start = input.GetProperty("start").GetString()!;
        int bias = input.GetProperty("bias").GetInt32();
        int greenPercent = input.GetProperty("green_percent").GetInt32();
        double threshold = input.GetProperty("threshold").GetDouble();
        List<string> steps = Labels(input.GetProperty("scores"), "col_labels");
        TracedGrid shown = t.Table("text", ["token", "greens so far"], steps);
        TracedPlot chart = t.Plot("detector", ["z-score", "threshold"], "tokens read", "z-score");
        t.Set("bias", bias);

        List<string> text = Generate(scores, vocabulary, key, start, bias, greenPercent, shown, t);

        // Somebody rewrites a few words before the text reaches the detector.
        foreach (JsonElement edit in input.GetProperty("edits").EnumerateArray())
        {
            int at = edit[0].GetInt32();
            string word = edit[1].GetString()!;
            text[at] = word;
            shown.SetText(Token, at, word);
            shown.Mark(Token, at, "frontier");
        }

        var (greens, z) = Detect(text, key, start, greenPercent, threshold, shown, chart, t);
        int count = text.Count;
        double most = ZScore(count, count, greenPercent);
        if (z >= threshold)
        {
            t.Note($"{greens} of {count} tokens are green: z = {Decimal(z)}, at or above {Decimal(threshold)}. Watermark detected");
        }
        else if (most < threshold)
        {
            t.Note($"{greens} of {count} tokens are green: z = {Decimal(z)}. Too short to tell: "
                + $"even {count} green tokens out of {count} would only give z = {Decimal(most)}");
        }
        else
        {
            t.Note($"{greens} of {count} tokens are green: z = {Decimal(z)}, below {Decimal(threshold)}. No watermark detected");
        }
    }
}
