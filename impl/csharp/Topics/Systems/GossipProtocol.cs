// Gossip (epidemic) protocol: a rumour starts at one node. In every round each node that is still
// spreading it tells a few neighbours chosen at random (push); in pull mode every node that has not
// heard it asks a random neighbour. Nobody coordinates, yet on a well-connected network the rumour
// reaches everyone in a number of rounds that grows like the logarithm of the size.
using System.Text.Json;
using Algoviz;

namespace Topics.Systems;

public static class GossipProtocol
{
    /// <summary>
    /// Spread a rumour from source and return the round in which each node heard it (-1 if never).
    /// mode is "push", "pull" or "push-pull". Each spreader pushes to fanout random neighbours a round;
    /// with stop &gt; 0, a spreader that finds it told someone who already knew loses interest with
    /// probability 1 / stop.
    /// </summary>
    public static int[] Gossip(TracedGraph g, Tracer t, ulong seed, int source, string mode, int fanout, int stop,
        int maxRounds)
    {
        int n = g.Size;
        var neighbours = Enumerable.Range(0, n).Select(_ => new List<int>()).ToList();
        foreach (var (u, v, _) in g.Edges)
        {
            neighbours[u].Add(v);
            neighbours[v].Add(u);
        }
        var prng = new Prng(seed);
        bool push = mode != "pull";
        bool pull = mode != "push";
        int[] heard = Enumerable.Repeat(-1, n).ToArray(); // the round each node heard the rumour
        bool[] spreading = new bool[n];
        TracedPlot chart = t.Plot("informed", ["informed"], "round", "nodes");

        heard[source] = 0;
        spreading[source] = true;
        g.MarkNode(source, "done");
        g.SetValue(source, 0);
        int informed = 1;
        chart.Add("informed", 0, informed);
        int rounds = 0;
        while (informed < n && rounds < maxRounds)
        {
            if (!pull && !spreading.Any(s => s))
            {
                break; // nobody is telling the rumour any more
            }
            rounds++;
            t.Set("round", rounds);
            var told = new List<int>(); // nodes that heard it this round; they spread it from the next round on
            if (push)
            {
                for (int u = 0; u < n; u++)
                {
                    if (!spreading[u] || neighbours[u].Count == 0)
                    {
                        continue;
                    }
                    for (int k = 0; k < fanout; k++)
                    {
                        int v = neighbours[u][prng.NextInt(neighbours[u].Count)];
                        g.Inspect(u, v);
                        if (heard[v] == -1)
                        {
                            heard[v] = rounds;
                            told.Add(v);
                            g.MarkEdge(u, v, "tree");
                            g.MarkNode(v, "frontier");
                            g.SetValue(v, rounds);
                        }
                        else if (stop > 0 && prng.NextInt(stop) == 0)
                        {
                            spreading[u] = false; // it already knew: lose interest
                            g.MarkNode(u, "visited");
                            break;
                        }
                    }
                }
            }
            if (pull)
            {
                for (int v = 0; v < n; v++)
                {
                    if (heard[v] != -1 || neighbours[v].Count == 0)
                    {
                        continue;
                    }
                    int u = neighbours[v][prng.NextInt(neighbours[v].Count)];
                    g.Inspect(v, u);
                    if (heard[u] != -1 && heard[u] < rounds) // u knew before this round began
                    {
                        heard[v] = rounds;
                        told.Add(v);
                        g.MarkEdge(u, v, "tree");
                        g.MarkNode(v, "frontier");
                        g.SetValue(v, rounds);
                    }
                }
            }
            foreach (int v in told)
            {
                spreading[v] = true;
                g.MarkNode(v, "done");
            }
            informed += told.Count;
            chart.Add("informed", rounds, informed);
        }

        if (informed == n)
        {
            t.Note($"Every node has heard the rumour after {rounds} rounds");
        }
        else
        {
            t.Note($"{n - informed} of {n} nodes have not heard the rumour");
        }
        return heard;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("done", "Informed");
        t.Legend("frontier", "Just heard");
        t.Legend("visited", "Lost interest");
        t.Legend("tree", "Told");
        TracedGraph g = t.Graph("network", input.GetProperty("graph"));
        Gossip(g, t, input.GetProperty("seed").GetUInt64(), input.GetProperty("source").GetInt32(),
            input.GetProperty("mode").GetString()!, input.GetProperty("fanout").GetInt32(),
            input.GetProperty("stop").GetInt32(), input.GetProperty("max_rounds").GetInt32());
    }
}
