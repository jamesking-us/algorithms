// Label propagation: every node keeps taking the label most common among its neighbours, until the labels settle into communities.
using System.Text.Json;
using Algoviz;

namespace Topics.Graphs;

public static class LabelPropagation
{
    public const int MaxRounds = 10;
    // How the communities are coloured at the end.
    private static readonly string[] Colours = ["done", "path", "visited", "pivot", "frontier", "target"];

    /// <summary>The labels that the most neighbours of u carry, smallest first. Empty if u has no neighbours.</summary>
    private static List<int> MostCommon(TracedGraph g, int[] label, int u)
    {
        int[] count = new int[g.Size];
        foreach (int v in g.Neighbors(u))
        {
            count[label[v]]++;
        }
        int best = count.Max();
        var result = new List<int>();
        for (int l = 0; l < g.Size; l++)
        {
            if (best > 0 && count[l] == best)
            {
                result.Add(l);
            }
        }
        return result;
    }

    /// <summary>Whether every node already carries one of the labels most common among its neighbours. Untraced.</summary>
    private static bool Settled(TracedGraph g, int[] label)
    {
        for (int u = 0; u < g.Size; u++)
        {
            int[] count = new int[g.Size];
            foreach ((int v, int w, double _) in g.Edges)
            {
                if (v == u)
                {
                    count[label[w]]++;
                }
                else if (w == u)
                {
                    count[label[v]]++;
                }
            }
            int best = count.Max();
            if (best > 0 && count[label[u]] < best)
            {
                return false;
            }
        }
        return true;
    }

    /// <summary>Return a community label for every node of an undirected graph: the number of the node it came from.</summary>
    public static int[] Propagate(TracedGraph g, Tracer t, Prng prng)
    {
        int n = g.Size;
        int[] label = new int[n]; // every node starts in a community of its own
        for (int v = 0; v < n; v++)
        {
            label[v] = v;
            g.SetValue(v, v);
        }
        var edges = g.Edges;
        bool[] inside = new bool[edges.Count]; // which edges are shown as joining two nodes of one community
        var order = Enumerable.Range(0, n).ToList();
        bool stable = false;
        for (int round = 1; round <= MaxRounds; round++)
        {
            t.Set("round", round);
            prng.Shuffle(order); // a fresh random order each round, so that no node always speaks last
            t.Set("order", string.Join(" ", order.Select(g.Label)));
            foreach (int u in order)
            {
                g.MarkNode(u, "active");
                List<int> best = MostCommon(g, label, u);
                if (best.Count > 0)
                {
                    int choice = best.Count == 1 ? best[0] : best[prng.NextInt(best.Count)]; // a tie is settled at random
                    if (choice != label[u])
                    {
                        label[u] = choice;
                        g.SetValue(u, choice);
                    }
                }
                g.MarkNode(u, "idle");
            }
            for (int k = 0; k < edges.Count; k++)
            {
                (int u, int v, _) = edges[k];
                if (inside[k] != (label[u] == label[v]))
                {
                    inside[k] = label[u] == label[v];
                    g.MarkEdge(u, v, inside[k] ? "tree" : "idle");
                }
            }
            if (Settled(g, label))
            {
                t.Note($"After round {round} every node has a label that most of its neighbours share: stop");
                stable = true;
                break;
            }
        }
        if (!stable)
        {
            t.Note($"Still not settled after {MaxRounds} rounds: stop anyway");
        }
        ColourCommunities(g, t, label);
        return label;
    }

    /// <summary>Give each community a colour, in order of its lowest-numbered node.</summary>
    private static void ColourCommunities(TracedGraph g, Tracer t, int[] label)
    {
        var seen = new List<int>();
        for (int v = 0; v < g.Size; v++)
        {
            if (!seen.Contains(label[v]))
            {
                seen.Add(label[v]);
                if (seen.Count <= Colours.Length)
                {
                    t.Legend(Colours[seen.Count - 1], $"Community {seen.Count}");
                }
            }
            int k = seen.IndexOf(label[v]);
            if (k < Colours.Length)
            {
                g.MarkNode(v, Colours[k]);
            }
        }
        t.Set("communities", seen.Count);
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("tree", "Inside a community");
        Propagate(t.Graph("g", input.GetProperty("graph")), t, new Prng(input.GetProperty("seed").GetUInt64()));
    }
}
