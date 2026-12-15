// Routing: classify each incoming request and send it to the handler that specialises in its kind. The
// classifier here is a stand-in for a model: it counts how many of the request's words are on each
// route's keyword list, picks the highest count, and falls back to a default route when no count
// reaches a threshold. Costs are illustrative.
using System.Text.Json;
using Algoviz;

namespace Topics.Agents;

public static class Routing
{
    private const int Router = 0; // node 0 of the graph; nodes 1 .. m are the routes, and the last node is the default

    /// <summary>How many of the words are keywords of a route. This is the whole of the stand-in classifier.</summary>
    public static int KeywordScore(IReadOnlyList<string> words, IReadOnlyList<string> keywords)
    {
        int score = 0;
        foreach (string word in words)
        {
            if (keywords.Contains(word))
            {
                score++;
            }
        }
        return score;
    }

    /// <summary>Route every request. keywords[r] belongs to route node r + 1, costs[v] is what the handler at
    /// node v charges for one request, and expected[i] is the node request i was meant for. Return the node
    /// chosen for each request, and the total cost.</summary>
    public static (List<int> Chosen, int Cost) Route(TracedGraph g, TracedGrid scores, Tracer t,
        IReadOnlyList<IReadOnlyList<string>> keywords, IReadOnlyList<int> costs, int minScore,
        IReadOnlyList<string> requests, IReadOnlyList<int> expected)
    {
        int m = keywords.Count;
        int fallback = m + 1;
        int[] handled = new int[m + 2];
        var chosen = new List<int>();
        int cost = 0;
        int wrong = 0;
        int last = -1;
        for (int i = 0; i < requests.Count; i++)
        {
            if (last >= 0)
            {
                g.MarkNode(last, "visited");
            }
            int row = scores.AddRow(requests[i]);
            string[] words = requests[i].Split(' ', StringSplitOptions.RemoveEmptyEntries);
            int best = fallback;
            int bestScore = 0;
            for (int r = 0; r < m; r++)
            {
                g.Inspect(Router, r + 1);
                int score = KeywordScore(words, keywords[r]);
                scores.Set(row, r, score);
                if (score > bestScore) // a tie stays with the earlier route
                {
                    bestScore = score;
                    best = r + 1;
                }
            }
            if (bestScore < minScore)
            {
                best = fallback; // too little evidence for any route
            }
            g.MarkEdge(Router, best, "path");
            g.MarkNode(best, "active");
            scores.Mark(row, best - 1, "path");
            handled[best]++;
            g.SetValue(best, handled[best]);
            cost += costs[best];
            t.Set("cost", cost);
            if (best != expected[i])
            {
                wrong++;
                scores.Mark(row, best - 1, "rejected");
                t.Note($"Misrouted: this request was meant for {g.Label(expected[i])}, but the count sends it to {g.Label(best)}");
            }
            chosen.Add(best);
            last = best;
        }
        int dearest = 0;
        for (int v = 1; v <= m + 1; v++)
        {
            dearest = Math.Max(dearest, costs[v]);
        }
        t.Note($"{requests.Count - wrong} of {requests.Count} requests reached the handler they were meant for. The cost is {cost}; sending every request to the dearest handler would cost {requests.Count * dearest}");
        return (chosen, cost);
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("path", "Chosen route");
        t.Legend("active", "Handling");
        t.Legend("visited", "Has handled");
        t.Legend("rejected", "Misrouted");
        TracedGraph g = t.Graph("routes", input.GetProperty("graph"));
        TracedGrid scores = t.Table("scores", [], Enumerable.Range(1, g.Size - 1).Select(g.Label).ToList());
        var keywords = input.GetProperty("keywords").EnumerateArray()
            .Select(list => (IReadOnlyList<string>)list.EnumerateArray().Select(word => word.GetString()!).ToList()).ToList();
        var costs = input.GetProperty("costs").EnumerateArray().Select(cost => cost.GetInt32()).ToList();
        var requests = input.GetProperty("requests").EnumerateArray().Select(r => r.GetProperty("text").GetString()!).ToList();
        var expected = input.GetProperty("requests").EnumerateArray().Select(r => r.GetProperty("expected").GetInt32()).ToList();
        Route(g, scores, t, keywords, costs, input.GetProperty("min_score").GetInt32(), requests, expected);
    }
}
