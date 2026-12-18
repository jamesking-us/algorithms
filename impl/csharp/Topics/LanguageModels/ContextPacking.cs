// Packing a context window: each retrieved chunk costs tokens and has a relevance score, and the
// prompt has a token budget. Three ways to choose: take chunks by score, take them by score per token,
// or find the best set exactly with the 0/1 knapsack recurrence. The first two are quick and can be
// wrong; the third is always right and costs a table.
//
// The chunks, their token counts and their scores are made up: no retriever or model runs here.
using System.Text.Json;
using Algoviz;

namespace Topics.LanguageModels;

public static class ContextPacking
{
    // The columns of the chunks table.
    private const int Tokens = 0, Score = 1, Per100 = 2, ByScore = 3, ByDensity = 4, Optimal = 5;
    private const int Used = 0, Total = 1; // the columns of the results table

    public sealed record Chunk(int Tokens, int Score);

    /// <summary>Is chunk a strictly better than chunk b? Densities are compared by cross-multiplying, with no division.</summary>
    public static bool Better(Chunk a, Chunk b, bool byDensity) =>
        byDensity ? a.Score * b.Tokens > b.Score * a.Tokens : a.Score > b.Score;

    /// <summary>The chunks from best to worst: by score, or by score per token. Equal ones stay in input order.</summary>
    public static List<int> Ranked(List<Chunk> chunks, bool byDensity)
    {
        var order = new List<int>();
        for (int i = 0; i < chunks.Count; i++)
        {
            int at = order.Count;
            while (at > 0 && Better(chunks[i], chunks[order[at - 1]], byDensity))
            {
                at--;
            }
            order.Insert(at, i);
        }
        return order;
    }

    /// <summary>Go down the ranking and take every chunk that still fits.</summary>
    public static List<int> Greedy(List<Chunk> chunks, int budget, bool byDensity, int column, TracedGrid table, Tracer t)
    {
        var chosen = new List<int>();
        int left = budget;
        foreach (int i in Ranked(chunks, byDensity))
        {
            t.Set("budget left", left);
            if (table.Get(i, Tokens) <= left)
            {
                left -= chunks[i].Tokens;
                chosen.Add(i);
                table.SetText(i, column, "in");
                table.Mark(i, column, "done");
            }
            else
            {
                table.SetText(i, column, "out");
                table.Mark(i, column, "rejected");
            }
        }
        t.Set("budget left", left);
        return chosen;
    }

    /// <summary>The largest number of tokens that divides every cost and the budget: the table needs one column per unit.</summary>
    public static int UnitOf(List<Chunk> chunks, int budget)
    {
        int unit = budget;
        foreach (Chunk chunk in chunks)
        {
            int a = unit;
            int b = chunk.Tokens;
            while (b != 0)
            {
                (a, b) = (b, a % b);
            }
            unit = a;
        }
        return unit;
    }

    /// <summary>
    /// The best set exactly. best[c] is the highest score reachable with c units of budget and the
    /// chunks seen so far; a chunk either leaves best[c] alone or improves it to best[c - cost] + score.
    /// </summary>
    public static List<int> Best(List<Chunk> chunks, int budget, int unit, TracedArray best, TracedGrid table)
    {
        int capacity = budget / unit;
        var took = new bool[chunks.Count, capacity + 1];
        for (int i = 0; i < chunks.Count; i++)
        {
            int cost = chunks[i].Tokens / unit;
            table.Mark(i, Tokens, "active");
            for (int c = capacity; c >= cost; c--) // downwards, so that a chunk is not used twice
            {
                int withChunk = best.Peek(c - cost) + chunks[i].Score;
                if (withChunk > best.Peek(c))
                {
                    best.Set(c, withChunk);
                    took[i, c] = true;
                }
            }
            table.Mark(i, Tokens, "idle");
        }

        // Walk back from the full budget to read off which chunks the best score used.
        var chosen = new List<int>();
        int at = capacity;
        for (int i = chunks.Count - 1; i >= 0; i--)
        {
            if (took[i, at])
            {
                chosen.Add(i);
                at -= chunks[i].Tokens / unit;
                table.SetText(i, Optimal, "in");
                table.Mark(i, Optimal, "done");
            }
            else
            {
                table.SetText(i, Optimal, "out");
                table.Mark(i, Optimal, "rejected");
            }
        }
        chosen.Reverse();
        return chosen;
    }

    /// <summary>Write a policy's tokens used and total score into the results table. Returns the score.</summary>
    private static int Report(TracedGrid results, int row, List<Chunk> chunks, List<int> chosen)
    {
        results.Set(row, Used, chosen.Sum(i => chunks[i].Tokens));
        int score = chosen.Sum(i => chunks[i].Score);
        results.Set(row, Total, score);
        return score;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("done", "In the prompt");
        t.Legend("rejected", "Left out");
        t.Legend("target", "The best score possible");
        t.Legend("frontier", "Below the best");
        List<string> names = input.GetProperty("chunks").EnumerateArray().Select(chunk => chunk[0].GetString()!).ToList();
        List<Chunk> chunks = input.GetProperty("chunks").EnumerateArray()
            .Select(chunk => new Chunk(chunk[1].GetInt32(), chunk[2].GetInt32())).ToList();
        int budget = input.GetProperty("budget").GetInt32();
        TracedGrid table = t.Table("chunks", names, ["tokens", "score", "per 100", "by score", "by density", "optimal"]);
        for (int i = 0; i < chunks.Count; i++)
        {
            table.Set(i, Tokens, chunks[i].Tokens);
            table.Set(i, Score, chunks[i].Score);
            table.Set(i, Per100, chunks[i].Score * 100 / chunks[i].Tokens);
        }
        TracedGrid results = t.Table("results", ["greedy by score", "greedy by density", "optimal"], ["tokens used", "score"]);
        t.Set("budget", budget);

        int byScore = Report(results, 0, chunks, Greedy(chunks, budget, false, ByScore, table, t));
        int byDensity = Report(results, 1, chunks, Greedy(chunks, budget, true, ByDensity, table, t));
        t.Set("budget left", null);

        int unit = UnitOf(chunks, budget);
        TracedArray best = t.Array("best score by budget", new int[budget / unit + 1]);
        t.Note($"The exact answer: one bar per {unit} tokens of budget, raised chunk by chunk");
        int bestScore = Report(results, 2, chunks, Best(chunks, budget, unit, best, table));

        results.Mark(0, Total, byScore == bestScore ? "target" : "frontier");
        results.Mark(1, Total, byDensity == bestScore ? "target" : "frontier");
        results.Mark(2, Total, "target");
        var missed = new List<string>();
        if (byScore < bestScore)
        {
            missed.Add("by score");
        }
        if (byDensity < bestScore)
        {
            missed.Add("by density");
        }
        if (missed.Count == 0)
        {
            t.Note($"Both greedy rules find the best score, {bestScore}");
        }
        else
        {
            t.Note($"The best score is {bestScore}. Greedy {string.Join(" and greedy ", missed)} missed it");
        }
    }
}
