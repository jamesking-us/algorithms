// The key-value cache: a model writes one token at a time, and every new token attends to all the
// tokens before it through their keys and values. Without a cache each step computes the keys and
// values of the whole prefix again; with it, each step computes one new row and reuses the rest.
// A request that shares only the start of an earlier one keeps the rows up to the first difference.
//
// The "model" is one attention head with hand-set weights and a made-up vocabulary: the mechanism of
// the cache is real, the text it writes means nothing.
using System.Text.Json;
using Algoviz;

namespace Topics.LanguageModels;

public static class KvCache
{
    // The columns of both tables; the colour of a row's token cell is the row's state.
    private const int Token = 0, K1 = 1, K2 = 2, V1 = 3, V2 = 4;
    private static readonly string[] Columns = ["token", "k1", "k2", "v1", "v2"];

    /// <summary>A matrix times a vector.</summary>
    public static int[] Times(int[][] matrix, int[] vector)
    {
        int[] result = new int[matrix.Length];
        for (int r = 0; r < matrix.Length; r++)
        {
            for (int c = 0; c < vector.Length; c++)
            {
                result[r] += matrix[r][c] * vector[c];
            }
        }
        return result;
    }

    /// <summary>
    /// One attention head. A position's input is the sum of the embeddings up to it: a stand-in for
    /// the layers below, in which every position has already taken in the tokens before it.
    /// </summary>
    public sealed class Model(JsonElement spec)
    {
        public List<string> Tokens { get; } = spec.GetProperty("vocabulary").EnumerateArray().Select(x => x.GetString()!).ToList();
        public int[][] Embedding { get; } = Matrix(spec.GetProperty("embedding")); // one vector per token
        public int[][] Query { get; } = Matrix(spec.GetProperty("query"));
        public int[][] Key { get; } = Matrix(spec.GetProperty("key"));
        public int[][] Value { get; } = Matrix(spec.GetProperty("value"));
        public int[][] Unembedding { get; } = Matrix(spec.GetProperty("unembedding")); // one vector per token

        private static int[][] Matrix(JsonElement rows) =>
            rows.EnumerateArray().Select(row => row.EnumerateArray().Select(x => x.GetInt32()).ToArray()).ToArray();

        /// <summary>The input vector of a position: the one before it plus this token's embedding.</summary>
        public int[] State(int[]? before, string token)
        {
            int[] e = Embedding[Tokens.IndexOf(token)];
            return before is null ? (int[])e.Clone() : e.Select((x, c) => before[c] + x).ToArray();
        }

        /// <summary>Attend from the last position over every key, mix the values and pick the best-scoring token.</summary>
        public string NextToken(int[] state, List<int[]> keys, List<int[]> values)
        {
            int[] q = Times(Query, state);
            int[] scores = keys.Select(k => q[0] * k[0] + q[1] * k[1]).ToArray();
            int largest = scores[0];
            foreach (int score in scores)
            {
                largest = Math.Max(largest, score);
            }
            double[] weights = scores.Select(score => Fmath.Exp(score - largest)).ToArray();
            double total = 0.0;
            foreach (double w in weights)
            {
                total += w;
            }
            double[] mixed = [0.0, 0.0];
            for (int j = 0; j < values.Count; j++)
            {
                mixed[0] += weights[j] / total * values[j][0];
                mixed[1] += weights[j] / total * values[j][1];
            }
            int best = 0;
            double bestScore = 0.0;
            for (int i = 0; i < Tokens.Count; i++)
            {
                double score = Unembedding[i][0] * mixed[0] + Unembedding[i][1] * mixed[1];
                if (i == 0 || score > bestScore)
                {
                    (best, bestScore) = (i, score);
                }
            }
            return Tokens[best];
        }
    }

    /// <summary>Counts the key-value rows one way of generating computes: per step on the chart, and in all.</summary>
    public sealed class Meter(string name, TracedPlot chart, Tracer t)
    {
        private int _steps;

        public int Total { get; private set; }

        public void Step(int rows)
        {
            _steps++;
            Total += rows;
            chart.Add(name, _steps, rows);
            t.Set("rows computed " + name, Total);
        }
    }

    /// <summary>Show a freshly computed key and value.</summary>
    private static void Write(TracedGrid table, int row, int[] key, int[] value)
    {
        table.Set(row, K1, key[0]);
        table.Set(row, K2, key[1]);
        table.Set(row, V1, value[0]);
        table.Set(row, V2, value[1]);
    }

    /// <summary>Write count tokens after the prompt, running the model over the whole text again at every step.</summary>
    public static List<string> GenerateUncached(Model model, List<string> prompt, int count, TracedGrid? table, Meter meter)
    {
        var text = new List<string>(prompt);
        int marked = 0; // rows already coloured as computed: here every row is computed again at every step
        if (table is not null)
        {
            foreach (string token in text)
            {
                int row = table.AddRow((table.Rows + 1).ToString());
                table.SetText(row, Token, token);
            }
        }
        for (int step = 0; step < count; step++)
        {
            int[]? state = null;
            var keys = new List<int[]>();
            var values = new List<int[]>();
            for (int j = 0; j < text.Count; j++)
            {
                state = model.State(state, text[j]);
                keys.Add(Times(model.Key, state));
                values.Add(Times(model.Value, state));
                if (table is not null)
                {
                    Write(table, j, keys[j], values[j]);
                    if (j >= marked)
                    {
                        table.Mark(j, Token, "frontier");
                        marked = j + 1;
                    }
                }
            }
            meter.Step(text.Count);
            string next = model.NextToken(state!, keys, values);
            text.Add(next);
            if (table is not null)
            {
                int row = table.AddRow((table.Rows + 1).ToString());
                table.SetText(row, Token, next);
            }
        }
        return text;
    }

    /// <summary>The keys and values of the text so far, one row per token, kept between steps and between requests.</summary>
    public sealed class Cache(TracedGrid table)
    {
        public List<string> Text { get; } = []; // the tokens the rows belong to
        public List<int[]> States { get; } = []; // each position's input vector: what the layers below would cache
        public List<int[]> Keys { get; } = [];
        public List<int[]> Values { get; } = [];
        private readonly List<int> _fresh = []; // the rows computed in the latest step
        private int _filled; // how many rows of the table show a key and a value

        /// <summary>The rows computed in the latest step are from now on rows that are reused.</summary>
        public void Settle()
        {
            foreach (int row in _fresh)
            {
                table.Mark(row, Token, "done");
            }
            _fresh.Clear();
        }

        /// <summary>
        /// Keep the rows of the longest prefix shared with the new prompt and throw the rest away: every
        /// later row was computed from a token that is no longer there. Returns the number of rows kept.
        /// </summary>
        public int KeepPrefix(List<string> prompt)
        {
            int kept = 0;
            while (kept < prompt.Count && kept < Text.Count && prompt[kept] == Text[kept])
            {
                kept++;
            }
            Settle();
            for (int row = kept; row < table.Rows; row++)
            {
                bool computed = row < _filled;
                if (computed || row >= prompt.Count) // a row with nothing computed that the prompt overwrites needs no mark
                {
                    table.Mark(row, Token, "rejected");
                }
                if (computed)
                {
                    foreach (int c in new[] { K1, K2, V1, V2 })
                    {
                        table.Clear(row, c);
                    }
                }
            }
            _filled = Math.Min(_filled, kept);
            Text.RemoveRange(kept, Text.Count - kept);
            States.RemoveRange(kept, States.Count - kept);
            Keys.RemoveRange(kept, Keys.Count - kept);
            Values.RemoveRange(kept, Values.Count - kept);
            return kept;
        }

        /// <summary>Put a token in the table, in a new row or in a row that was thrown away. Its key and value are not computed yet.</summary>
        public void Show(int row, string token)
        {
            if (row == table.Rows)
            {
                table.AddRow((row + 1).ToString());
            }
            else
            {
                table.Mark(row, Token, "idle");
            }
            table.SetText(row, Token, token);
        }

        /// <summary>Compute the key and value of one more token. Nothing already stored is touched.</summary>
        public void Append(Model model, string token)
        {
            int row = Text.Count;
            int[] state = model.State(row > 0 ? States[row - 1] : null, token);
            Text.Add(token);
            States.Add(state);
            Keys.Add(Times(model.Key, state));
            Values.Add(Times(model.Value, state));
            Write(table, row, Keys[row], Values[row]);
            _filled = row + 1;
            table.Mark(row, Token, "frontier");
            _fresh.Add(row);
        }
    }

    /// <summary>Write count tokens after the prompt, computing only the rows the cache does not hold.</summary>
    public static List<string> GenerateCached(Model model, List<string> prompt, int count, Cache cache, Meter meter)
    {
        int kept = cache.KeepPrefix(prompt);
        var text = new List<string>(prompt);
        for (int row = kept; row < text.Count; row++)
        {
            cache.Show(row, text[row]);
        }
        for (int step = 0; step < count; step++)
        {
            cache.Settle();
            int computed = 0;
            while (cache.Text.Count < text.Count)
            {
                cache.Append(model, text[cache.Text.Count]);
                computed++;
            }
            meter.Step(computed);
            string token = model.NextToken(cache.States[^1], cache.Keys, cache.Values);
            text.Add(token);
            cache.Show(text.Count - 1, token);
        }
        return text;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("frontier", "Computed in this step");
        t.Legend("done", "Reused from the cache");
        t.Legend("rejected", "Thrown away");
        var model = new Model(input.GetProperty("model"));
        TracedPlot chart = t.Plot("work per step", ["without cache", "with cache"], "step", "rows computed");
        TracedGrid? recomputed = input.GetProperty("show_uncached").GetBoolean() ? t.Table("recomputed", new List<string>(), Columns) : null;
        var cache = new Cache(t.Table("cache", new List<string>(), Columns));
        var plain = new Meter("without cache", chart, t);
        var cached = new Meter("with cache", chart, t);
        List<JsonElement> requests = input.GetProperty("requests").EnumerateArray().ToList();
        for (int r = 0; r < requests.Count; r++)
        {
            List<string> prompt = requests[r].GetProperty("prompt").GetString()!
                .Split(' ', StringSplitOptions.RemoveEmptyEntries).ToList();
            int count = requests[r].GetProperty("generate").GetInt32();
            if (requests.Count > 1)
            {
                t.Set("request", r + 1);
            }
            // Only the first request's uncached run is drawn; later ones are run just to count their work.
            int plainBefore = plain.Total;
            int cachedBefore = cached.Total;
            List<string> expected = GenerateUncached(model, prompt, count, r == 0 ? recomputed : null, plain);
            List<string> text = GenerateCached(model, prompt, count, cache, cached);
            string same = text.SequenceEqual(expected) ? "the same text" : "a different text";
            t.Note($"Request {r + 1}: \"{string.Join(" ", text.Skip(prompt.Count))}\" after \"{string.Join(" ", prompt)}\". "
                + $"With the cache: {same}, {cached.Total - cachedBefore} rows computed instead of "
                + $"{plain.Total - plainBefore}");
        }
    }
}
