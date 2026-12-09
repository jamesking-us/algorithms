// Stoer-Wagner minimum cut: order the nodes by how tightly each joins the ones before it, then merge the last two.
using System.Text.Json;
using Algoviz;

namespace Topics.Graphs;

public static class StoerWagnerMinCut
{
    /// <summary>
    /// An undirected weighted graph whose nodes can be merged. Each surviving node stands for a group
    /// of the original nodes. Weight[a, b] is the total weight of the edges between groups a and b,
    /// and one of those edges, Carrier[a, b], is shown with that total; any others between the two
    /// groups are ruled out.
    /// </summary>
    private sealed class Contraction
    {
        public readonly TracedGraph G;
        public readonly List<int> Tail = [];
        public readonly List<int> Head = [];
        public readonly List<int> Original = [];
        public readonly int[,] Weight;
        public readonly int[,] Carrier; // an edge between the two groups, or -1
        public readonly List<int>[] Members;
        public readonly bool[] Alive;
        public readonly bool[] Shown; // whether the node has a number beside it
        public readonly bool[] Absorbed; // whether the edge is ruled out

        public Contraction(TracedGraph g)
        {
            G = g;
            int n = g.Size;
            Weight = new int[n, n];
            Carrier = new int[n, n];
            for (int a = 0; a < n; a++)
            {
                for (int b = 0; b < n; b++)
                {
                    Carrier[a, b] = -1;
                }
            }
            foreach (var (u, v, w) in g.Edges)
            {
                Tail.Add(u);
                Head.Add(v);
                Original.Add((int)w);
            }
            for (int k = 0; k < Original.Count; k++)
            {
                int u = Tail[k], v = Head[k];
                Weight[u, v] += Original[k];
                Weight[v, u] += Original[k];
                Carrier[u, v] = k;
                Carrier[v, u] = k;
            }
            Members = new List<int>[n];
            for (int u = 0; u < n; u++)
            {
                Members[u] = [u];
            }
            Alive = Enumerable.Repeat(true, n).ToArray();
            Shown = new bool[n];
            Absorbed = new bool[Original.Count];
        }

        /// <summary>Groups a and b are joined by this total weight: show it on the edge that carries it.</summary>
        private void Connect(int a, int b, int total)
        {
            Weight[a, b] = total;
            Weight[b, a] = total;
            int k = Carrier[a, b];
            G.SetWeight(Tail[k], Head[k], total);
        }

        /// <summary>Fold group `gone` into group `keep`: every edge out of `gone` now leaves `keep`.</summary>
        public void Merge(int keep, int gone)
        {
            int k = Carrier[keep, gone];
            if (k != -1)
            {
                Absorbed[k] = true;
                G.MarkEdge(Tail[k], Head[k], "rejected"); // inside one group now: no cut can use it
            }
            for (int x = 0; x < G.Size; x++)
            {
                if (Alive[x] && x != keep && x != gone && Weight[gone, x] > 0)
                {
                    if (Carrier[keep, x] == -1)
                    {
                        Carrier[keep, x] = Carrier[gone, x]; // the edge out of `gone` carries on as it is
                        Carrier[x, keep] = Carrier[gone, x];
                        Weight[keep, x] = Weight[gone, x];
                        Weight[x, keep] = Weight[gone, x];
                    }
                    else
                    {
                        Connect(keep, x, Weight[keep, x] + Weight[gone, x]);
                        int other = Carrier[gone, x];
                        Absorbed[other] = true;
                        G.MarkEdge(Tail[other], Head[other], "rejected"); // its weight now counts on the other edge
                    }
                }
            }
            Alive[gone] = false;
            Members[keep].AddRange(Members[gone]);
            G.MarkNode(gone, "rejected");
        }
    }

    private static string Names(TracedGraph g, List<int> group)
    {
        var labels = group.Order().Select(g.Label).ToList();
        return labels.Count == 1 ? labels[0] : string.Join(", ", labels.Take(labels.Count - 1)) + " and " + labels[^1];
    }

    /// <summary>
    /// Add the groups one at a time, always the one joined most heavily to those already added.
    /// Returns the last two added and the weight joining the last one to all the others: the cut of the phase.
    /// </summary>
    private static (int Before, int Last, int Cut) Phase(Contraction net)
    {
        TracedGraph g = net.G;
        int n = g.Size;
        bool[] added = new bool[n];
        int[] joined = new int[n]; // the weight joining each group to the groups added so far
        int remaining = net.Alive.Count(alive => alive);
        int current = Array.IndexOf(net.Alive, true);
        int before = -1;
        while (true)
        {
            added[current] = true;
            remaining--;
            g.MarkNode(current, "visited");
            if (remaining == 0)
            {
                break;
            }
            for (int x = 0; x < n; x++)
            {
                if (net.Alive[x] && !added[x] && net.Weight[current, x] > 0)
                {
                    int k = net.Carrier[current, x];
                    g.Inspect(net.Tail[k], net.Head[k]);
                    joined[x] += net.Weight[current, x];
                    g.SetValue(x, joined[x]);
                    net.Shown[x] = true;
                }
            }
            int best = -1;
            for (int x = 0; x < n; x++)
            {
                if (net.Alive[x] && !added[x] && (best == -1 || joined[x] > joined[best]))
                {
                    best = x;
                }
            }
            before = current;
            current = best;
        }
        g.MarkNode(before, "pivot");
        g.MarkNode(current, "target");
        return (before, current, joined[current]);
    }

    /// <summary>Return the weight of a minimum cut and, for each node, whether it is on the first side of it.</summary>
    public static (int Weight, bool[] OnSide) MinCut(TracedGraph g, Tracer t)
    {
        var net = new Contraction(g);
        int n = g.Size;
        int best = -1;
        var side = new List<int>();
        for (int number = 1; number < n; number++)
        {
            t.Set("phase", number);
            if (number > 1)
            {
                for (int u = 0; u < n; u++) // wipe the last phase's marks and numbers
                {
                    if (net.Alive[u])
                    {
                        g.MarkNode(u, "idle");
                        if (net.Shown[u])
                        {
                            net.Shown[u] = false;
                            g.SetValue(u, null);
                        }
                    }
                }
            }
            var (before, last, cut) = Phase(net);
            t.Set("cut of the phase", cut);
            t.Note($"Cut of the phase: {Names(g, net.Members[last])} against the rest, weight {cut}");
            if (best == -1 || cut < best)
            {
                best = cut;
                side = [.. net.Members[last]];
                t.Set("best cut", best);
            }
            net.Merge(before, last);
        }

        // Show the best cut on the original graph.
        bool[] onSide = new bool[n];
        foreach (int u in side)
        {
            onSide[u] = true;
        }
        for (int u = 0; u < n; u++)
        {
            if (net.Shown[u])
            {
                g.SetValue(u, null);
            }
            g.MarkNode(u, onSide[u] ? "visited" : "idle");
        }
        for (int k = 0; k < net.Original.Count; k++)
        {
            int u = net.Tail[k], v = net.Head[k];
            if ((int)g.Weight(u, v) != net.Original[k])
            {
                g.SetWeight(u, v, net.Original[k]);
            }
            if (onSide[u] != onSide[v])
            {
                g.MarkEdge(u, v, "target");
            }
            else if (net.Absorbed[k])
            {
                g.MarkEdge(u, v, "idle");
            }
        }
        if (n > 1)
        {
            t.Note($"The lightest cut of any phase is a minimum cut: {Names(g, side)} against the rest, weight {best}");
        }
        return (best, onSide);
    }

    public static void Run(JsonElement input, Tracer t) => MinCut(t.Graph("g", input.GetProperty("graph")), t);
}
