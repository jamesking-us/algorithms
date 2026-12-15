// A bigram language model: count which token follows which, turn the counts into probabilities, and write text one token at a time.
using System.Text.Json;
using Algoviz;

namespace Topics.LanguageModels;

public static class NGramLanguageModel
{
    public const string End = "END"; // the token that closes every sentence of the corpus, and stops generation when it is chosen

    /// <summary>The tokens of a text. Here a token is a word: a stretch between spaces.</summary>
    public static List<string> SplitTokens(string text) =>
        text.Split(' ', StringSplitOptions.RemoveEmptyEntries).ToList();

    /// <summary>Add one to counts[a][b] for every token b that directly follows a token a. The sentence ends with End.</summary>
    public static void CountBigrams(List<string> sentence, List<string> vocabulary, TracedGrid counts)
    {
        List<string> tokens = [.. sentence, End];
        for (int i = 0; i + 1 < tokens.Count; i++)
        {
            int row = vocabulary.IndexOf(tokens[i]);
            int col = vocabulary.IndexOf(tokens[i + 1]);
            counts.Set(row, col, counts.Value(row, col) + 1);
        }
    }

    /// <summary>Divide every count by the total of its row: row a becomes the chance of each token coming after a.</summary>
    public static void Normalise(TracedGrid counts, TracedGrid probabilities)
    {
        for (int row = 0; row < counts.Rows; row++)
        {
            int total = 0;
            for (int col = 0; col < counts.Cols; col++)
            {
                total += counts.Value(row, col);
            }
            for (int col = 0; col < counts.Cols; col++)
            {
                if (counts.Value(row, col) > 0)
                {
                    probabilities.SetReal(row, col, (double)counts.Value(row, col) / total);
                }
            }
        }
    }

    /// <summary>Greedy choice: the token with the largest probability in the row; the earliest of several equal.</summary>
    public static int MostLikely(TracedGrid probabilities, int row)
    {
        int best = -1;
        double bestP = 0.0;
        for (int col = 0; col < probabilities.Cols; col++)
        {
            if (probabilities.RealValue(row, col) == 0.0)
            {
                continue; // never seen after this token
            }
            double p = probabilities.GetReal(row, col);
            if (p > bestP)
            {
                best = col;
                bestP = p;
            }
        }
        return best;
    }

    /// <summary>Sampled choice: walk along the row adding up probabilities, and stop where the total passes `draw`.</summary>
    public static int Sample(TracedGrid probabilities, int row, double draw)
    {
        int chosen = -1;
        double cumulative = 0.0;
        for (int col = 0; col < probabilities.Cols; col++)
        {
            if (probabilities.RealValue(row, col) == 0.0)
            {
                continue;
            }
            cumulative += probabilities.GetReal(row, col);
            chosen = col;
            if (draw < cumulative)
            {
                break;
            }
        }
        return chosen;
    }

    /// <summary>
    /// Extend the prompt one token at a time until End is chosen or `maxTokens` tokens have been written.
    /// Each choice looks at one row of the table, the row of the last token: that token is the whole
    /// context window of a bigram model.
    /// </summary>
    public static List<string> Generate(List<string> prompt, List<string> vocabulary, TracedGrid probabilities,
        TracedGrid output, int maxTokens, bool greedy, Prng prng, Tracer t)
    {
        var text = new List<string>(prompt);
        for (int i = 0; i < text.Count; i++)
        {
            output.SetText(0, i, text[i]);
            output.Mark(0, i, "visited");
        }
        for (int made = 0; made < maxTokens; made++)
        {
            int last = text.Count - 1;
            int row = vocabulary.IndexOf(text[last]);
            if (row < 0 || row >= probabilities.Rows)
            {
                output.Mark(0, last, "rejected");
                t.Note($"The corpus never used {text[last]}: the model has no counts to go on and stops");
                return text;
            }
            output.Mark(0, last, "active");
            int col;
            if (greedy)
            {
                col = MostLikely(probabilities, row);
            }
            else
            {
                double draw = prng.NextDouble();
                t.Set("draw", draw);
                col = Sample(probabilities, row, draw);
            }
            probabilities.Mark(row, col, "path");
            output.Mark(0, last, last < prompt.Count ? "visited" : "idle");
            text.Add(vocabulary[col]);
            output.SetText(0, last + 1, vocabulary[col]);
            t.Set("tokens written", made + 1);
            if (vocabulary[col] == End)
            {
                output.Mark(0, last + 1, "done");
                return text;
            }
        }
        t.Note($"The limit of {maxTokens} output tokens is reached: the text is cut off without an end token");
        return text;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("visited", "Prompt");
        t.Legend("active", "Context: the last token");
        t.Legend("path", "Chosen");
        t.Legend("done", "End token");
        t.Legend("rejected", "Unknown token");
        List<List<string>> sentences =
            input.GetProperty("corpus").EnumerateArray().Select(sentence => SplitTokens(sentence.GetString()!)).ToList();
        var vocabulary = new List<string>(); // every token of the corpus in the order first met, then End
        foreach (List<string> sentence in sentences)
        {
            foreach (string token in sentence)
            {
                if (!vocabulary.Contains(token))
                {
                    vocabulary.Add(token);
                }
            }
        }
        var words = new List<string>(vocabulary);
        vocabulary.Add(End);
        List<string> prompt = SplitTokens(input.GetProperty("prompt").GetString()!);
        int maxTokens = input.GetProperty("max_tokens").GetInt32();

        TracedGrid counts = t.Table("counts", words, vocabulary);
        for (int s = 0; s < sentences.Count; s++)
        {
            t.Note($"Sentence {s + 1}: {string.Join(" ", sentences[s])}");
            CountBigrams(sentences[s], vocabulary, counts);
        }
        TracedGrid probabilities = t.Table("probabilities", words, vocabulary);
        Normalise(counts, probabilities);

        TracedGrid output = t.Table("output", ["token"],
            Enumerable.Range(1, prompt.Count + maxTokens).Select(i => i.ToString()).ToList());
        t.Set("max output tokens", maxTokens);
        Generate(prompt, vocabulary, probabilities, output, maxTokens, input.GetProperty("mode").GetString() == "greedy",
            new Prng(input.GetProperty("seed").GetUInt64()), t);
    }
}
