// Repo map: choose which files of a repository to outline for the model. Files are nodes and an
// edge runs from a file to each file it refers to. Rank the files by personalised PageRank, a walk
// along the references that keeps restarting at the files in the conversation, then take outlines in
// rank order until the token budget is full.
//
// No language model runs here. The graph and the outlines are scripted, and a token is a word.
using System.Text.Json;
using Algoviz;

namespace Topics.LanguageModels;

public static class RepoMap
{
    private const double Damping = 0.85; // the share of a file's rank that follows its references; the rest restarts
    private const double Tolerance = 0.0001; // stop when a round changes the ranks by less than this in total
    private const int MaxRounds = 100;
    private const int ShownRounds = 2; // rounds recorded in full before the trace skips ahead
    private const double ChatWeight = 50.0; // extra restart weight for a file in the conversation; every file has 1 to begin with

    public sealed record Conversation(string Name, List<int> Files);

    /// <summary>Tokens of an outline, counting a token as a word.</summary>
    public static int CountWords(string text) => text.Split(' ', StringSplitOptions.RemoveEmptyEntries).Length;

    /// <summary>Where the walk restarts: mostly at the conversation's files, evenly everywhere without any.</summary>
    public static double[] RestartWeights(int n, List<int> conversation)
    {
        double[] weight = new double[n];
        Array.Fill(weight, 1.0);
        foreach (int f in conversation)
        {
            weight[f] += ChatWeight;
        }
        double total = 0.0;
        for (int f = 0; f < n; f++)
        {
            total += weight[f];
        }
        for (int f = 0; f < n; f++)
        {
            weight[f] = weight[f] / total;
        }
        return weight;
    }

    /// <summary>Rank every file. The ranks are positive and add up to 1.</summary>
    public static double[] PersonalisedPagerank(TracedGraph g, double[] restart, Tracer t)
    {
        int n = g.Size;
        var links = new List<int>[n]; // the files each file refers to
        for (int u = 0; u < n; u++)
        {
            links[u] = [];
        }
        foreach (var (u, v, _) in g.Edges)
        {
            links[u].Add(v);
        }
        double[] rank = (double[])restart.Clone();
        for (int u = 0; u < n; u++)
        {
            g.SetValue(u, rank[u]);
        }
        int rounds = 0;
        double change = 1.0;
        while (change >= Tolerance && rounds < MaxRounds)
        {
            rounds++;
            if (rounds == ShownRounds + 1)
            {
                t.Note("Each round moves less than the one before. The trace skips ahead to the round where the ranks settle");
                t.Pause();
            }
            double stranded = 0.0; // rank held by files that refer to nothing
            for (int u = 0; u < n; u++)
            {
                if (links[u].Count == 0)
                {
                    stranded += rank[u];
                }
            }
            double[] newRank = new double[n];
            for (int v = 0; v < n; v++)
            {
                newRank[v] = (1.0 - Damping) * restart[v] + Damping * stranded * restart[v];
            }
            for (int u = 0; u < n; u++)
            {
                if (links[u].Count > 0)
                {
                    double gift = Damping * rank[u] / links[u].Count;
                    foreach (int v in links[u])
                    {
                        newRank[v] += gift;
                    }
                }
            }
            change = 0.0;
            for (int u = 0; u < n; u++)
            {
                change += Math.Abs(newRank[u] - rank[u]);
                rank[u] = newRank[u];
                g.SetValue(u, rank[u]);
            }
        }
        t.Resume();
        if (rounds > ShownRounds)
        {
            for (int u = 0; u < n; u++)
            {
                g.SetValue(u, rank[u]);
            }
        }
        return rank;
    }

    /// <summary>The files from highest rank to lowest, earlier file first among equals.</summary>
    public static List<int> ByRank(double[] rank)
    {
        var order = new List<int>();
        for (int f = 0; f < rank.Length; f++)
        {
            int at = order.Count;
            while (at > 0 && rank[order[at - 1]] < rank[f])
            {
                at--;
            }
            order.Insert(at, f);
        }
        return order;
    }

    /// <summary>For each conversation in turn, the files whose outlines go in the map, best first.</summary>
    public static List<List<int>> BuildMaps(TracedGraph g, List<string> outlines, int budget,
        List<Conversation> conversations, Tracer t)
    {
        int n = g.Size;
        List<int> tokens = outlines.Select(CountWords).ToList();
        List<string> names = conversations.Select(c => c.Name).ToList();
        TracedGrid ranks = t.Table("rank in thousandths", Enumerable.Range(0, n).Select(g.Label).ToList(), names);
        TracedGrid repoMap = t.Table("repo map", new List<string>(), ["conversation", "tokens", "total"]);
        t.Set("token budget", budget);
        var maps = new List<List<int>>();
        for (int c = 0; c < conversations.Count; c++)
        {
            List<int> files = conversations[c].Files;
            if (c > 0)
            {
                for (int f = 0; f < n; f++)
                {
                    g.MarkNode(f, "idle");
                }
            }
            t.Set("conversation", conversations[c].Name);
            foreach (int f in files)
            {
                g.MarkNode(f, "target");
                ranks.Mark(f, c, "target");
            }
            double[] rank = PersonalisedPagerank(g, RestartWeights(n, files), t);
            for (int f = 0; f < n; f++)
            {
                ranks.Set(f, c, (int)(rank[f] * 1000.0 + 0.5));
            }

            // Take outlines in rank order until the next one does not fit.
            var chosen = new List<int>();
            int used = 0;
            foreach (int f in ByRank(rank))
            {
                if (files.Contains(f))
                {
                    continue; // the model already has the whole file
                }
                if (used + tokens[f] > budget)
                {
                    g.MarkNode(f, "rejected");
                    ranks.Mark(f, c, "rejected");
                    t.Note($"{g.Label(f)} is next by rank, but its {tokens[f]} tokens would take the map past "
                        + $"the budget of {budget}: the map is full at {used}");
                    break;
                }
                used += tokens[f];
                chosen.Add(f);
                g.MarkNode(f, "done");
                ranks.Mark(f, c, "done");
                int row = repoMap.AddRow(outlines[f]);
                repoMap.Set(row, 0, c + 1);
                repoMap.Set(row, 1, tokens[f]);
                repoMap.Set(row, 2, used);
            }
            t.Set("map tokens", used);
            maps.Add(chosen);
        }
        return maps;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("target", "In the conversation");
        t.Legend("done", "In the map");
        t.Legend("rejected", "Does not fit");
        TracedGraph g = t.Graph("repo", input.GetProperty("graph"));
        List<string> outlines = input.GetProperty("outlines").EnumerateArray().Select(o => o.GetString()!).ToList();
        var conversations = new List<Conversation>();
        foreach (JsonElement item in input.GetProperty("conversations").EnumerateArray())
        {
            List<int> files = item.GetProperty("files").EnumerateArray().Select(f => f.GetInt32()).ToList();
            conversations.Add(new Conversation(item.GetProperty("name").GetString()!, files));
        }
        BuildMaps(g, outlines, input.GetProperty("budget").GetInt32(), conversations, t);
    }
}
