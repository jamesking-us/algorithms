// Bridges and articulation points: one depth-first search finds every edge and node the graph cannot lose.
using System.Text.Json;
using Algoviz;

namespace Topics.Graphs;

public static class BridgesAndArticulationPoints
{
    private const int Disc = 0, Low = 1; // the two rows of the table

    /// <summary>A depth-first search that numbers nodes as it discovers them and tracks how high each subtree can climb.</summary>
    private sealed class Search(TracedGraph g, Tracer t)
    {
        private readonly TracedGrid _times = t.Table("times", ["disc", "low"], Enumerable.Range(0, g.Size).Select(g.Label).ToList());
        private readonly int[] _low = new int[g.Size]; // the earliest node its subtree reaches with at most one edge that leaves the tree
        private int _clock;

        public readonly int[] DiscoveredAt = new int[g.Size]; // when each node was discovered, counting from 1; 0: not yet
        public readonly List<(int Parent, int Child)> Bridges = [];
        public readonly bool[] IsCut = new bool[g.Size];

        private void SetLow(int u, int time)
        {
            _low[u] = time;
            _times.Set(Low, u, time);
            g.SetValue(u, time);
        }

        /// <summary>Explore everything reachable from u that is not discovered yet. `parent` is -1 at a root.</summary>
        public void Visit(int u, int parent)
        {
            t.Enter("visit", [("node", g.Label(u))]);
            _clock++;
            DiscoveredAt[u] = _clock;
            _times.Set(Disc, u, _clock);
            SetLow(u, _clock);
            g.MarkNode(u, "active");
            int children = 0;
            foreach (int v in g.Neighbors(u))
            {
                if (v == parent)
                {
                    continue; // the edge we came down
                }
                if (DiscoveredAt[v] == 0)
                {
                    children++;
                    if (parent == -1 && children == 2)
                    {
                        FoundRootCut(u);
                    }
                    g.MarkEdge(u, v, "tree");
                    Visit(v, u);
                    if (_low[v] < _low[u])
                    {
                        SetLow(u, _low[v]); // whatever v's subtree reaches, u's subtree reaches too
                    }
                    if (_low[v] > DiscoveredAt[u])
                    {
                        FoundBridge(u, v);
                    }
                    if (parent != -1 && _low[v] >= DiscoveredAt[u] && !IsCut[u])
                    {
                        FoundCut(u, v);
                    }
                }
                else if (DiscoveredAt[v] < DiscoveredAt[u])
                {
                    g.MarkEdge(u, v, "rejected"); // an edge back up to an ancestor: it closes a cycle
                    if (DiscoveredAt[v] < _low[u])
                    {
                        SetLow(u, DiscoveredAt[v]);
                    }
                }
            }
            if (!IsCut[u])
            {
                g.MarkNode(u, "visited");
            }
            t.Exit();
        }

        private void FoundBridge(int u, int v)
        {
            t.Note($"low[{g.Label(v)}] = {_low[v]} > disc[{g.Label(u)}] = {DiscoveredAt[u]}: nothing under "
                + $"{g.Label(v)} reaches {g.Label(u)} or higher, so {g.Label(u)} – {g.Label(v)} is a bridge");
            Bridges.Add((u, v));
            g.MarkEdge(u, v, "target");
            t.Set("bridges", Bridges.Count);
        }

        private void FoundCut(int u, int v)
        {
            t.Note($"low[{g.Label(v)}] = {_low[v]} ≥ disc[{g.Label(u)}] = {DiscoveredAt[u]}: everything under "
                + $"{g.Label(v)} hangs on {g.Label(u)}, so {g.Label(u)} is a cut vertex");
            MarkCut(u);
        }

        private void FoundRootCut(int u)
        {
            t.Note($"{g.Label(u)} is where the search began and it has a second subtree: "
                + $"only {g.Label(u)} joins the two, so it is a cut vertex");
            MarkCut(u);
        }

        private void MarkCut(int u)
        {
            IsCut[u] = true;
            g.MarkNode(u, "target");
            t.Set("cut vertices", IsCut.Count(cut => cut));
        }
    }

    /// <summary>Return the bridges, as (parent, child) pairs in the order they are proved, and the cut vertices.</summary>
    public static (List<(int Parent, int Child)> Bridges, List<int> CutVertices) Find(TracedGraph g, Tracer t)
    {
        var search = new Search(g, t);
        t.Set("bridges", 0);
        t.Set("cut vertices", 0);
        for (int start = 0; start < g.Size; start++)
        {
            if (search.DiscoveredAt[start] == 0)
            {
                search.Visit(start, -1);
            }
        }
        return (search.Bridges, Enumerable.Range(0, g.Size).Where(u => search.IsCut[u]).ToList());
    }

    public static void Run(JsonElement input, Tracer t) => Find(t.Graph("g", input.GetProperty("graph")), t);
}
