// Chu-Liu/Edmonds: the cheapest set of edges that reaches every node from a root, by choosing and contracting cycles.
using System.Text.Json;
using Algoviz;

namespace Topics.Graphs;

public static class ChuLiuEdmonds
{
    /// <summary>An edge of a contracted graph: one of the original edges, K, with its ends as numbered in that graph.</summary>
    private readonly record struct LevelEdge(int U, int V, int W, int K);

    /// <summary>
    /// A directed weighted graph, the root, and what the contractions have done to it so far. An edge
    /// of a contracted graph is still one of the original edges, with its ends renamed: a node made by
    /// contracting a cycle gets a new number from n upwards.
    /// </summary>
    private sealed class Arborescence
    {
        private readonly TracedGraph _g;
        private readonly Tracer _t;
        private readonly int _root;
        private readonly List<List<int>> _members = []; // the original nodes inside each node, contracted ones included

        public readonly List<int> Tail = [];
        public readonly List<int> Head = [];
        public readonly List<int> Original = [];
        public readonly List<string> State = []; // how each edge is marked
        public readonly int[] Taken; // how much has been taken off every edge into each original node
        public int Contractions;

        public Arborescence(TracedGraph g, Tracer t, int root)
        {
            _g = g;
            _t = t;
            _root = root;
            foreach (var (u, v, w) in g.Edges)
            {
                Tail.Add(u);
                Head.Add(v);
                Original.Add((int)w);
                State.Add("idle");
            }
            for (int u = 0; u < g.Size; u++)
            {
                _members.Add([u]);
            }
            Taken = new int[g.Size];
        }

        public void Paint(int k, string state)
        {
            if (State[k] != state)
            {
                State[k] = state;
                _g.MarkEdge(Tail[k], Head[k], state);
            }
        }

        private string Names(List<int> group)
        {
            var labels = group.Order().Select(_g.Label).ToList();
            return labels.Count == 1 ? labels[0] : string.Join(", ", labels.Take(labels.Count - 1)) + " and " + labels[^1];
        }

        /// <summary>The original edges of a cheapest arborescence of this graph, or null if some node cannot be reached.</summary>
        public List<int>? Solve(List<int> nodes, List<LevelEdge> edges, int depth)
        {
            _t.Enter("solve", [("depth", depth), ("nodes", nodes.Count)]);
            // Every node but the root takes its cheapest incoming edge (the first, if several tie).
            int[] cheapest = new int[_members.Count]; // an index into `edges`
            Array.Fill(cheapest, -1);
            for (int i = 0; i < edges.Count; i++)
            {
                var e = edges[i];
                if (e.V != _root)
                {
                    _g.Inspect(Tail[e.K], Head[e.K]);
                    if (cheapest[e.V] == -1 || e.W < edges[cheapest[e.V]].W)
                    {
                        cheapest[e.V] = i;
                    }
                }
            }
            foreach (int v in nodes)
            {
                if (v == _root)
                {
                    continue;
                }
                if (cheapest[v] == -1)
                {
                    _t.Note($"No edge leads into {Names(_members[v])} from anywhere else, so the root cannot reach it");
                    foreach (int x in _members[v])
                    {
                        _g.MarkNode(x, "rejected");
                    }
                    _t.Exit();
                    return null;
                }
                Paint(edges[cheapest[v]].K, "frontier");
            }

            int[] parent = new int[_members.Count];
            foreach (int v in nodes)
            {
                parent[v] = v == _root ? -1 : edges[cheapest[v]].U;
            }
            List<int> cycle = FindCycle(nodes, parent);
            if (cycle.Count == 0)
            {
                _t.Exit();
                return nodes.Where(v => v != _root).Select(v => edges[cheapest[v]].K).ToList();
            }

            // Contract the cycle into one new node. An edge entering the cycle at v now costs what it
            // would add to the cycle: its weight less the weight of v's own choice, which it replaces.
            bool[] inside = new bool[_members.Count + 1];
            var group = new List<int>();
            foreach (int v in cycle)
            {
                inside[v] = true;
                group.AddRange(_members[v]);
            }
            _t.Note($"The cheapest edges into {Names(group)} form a cycle: contract it into one node");
            foreach (int v in cycle)
            {
                Paint(edges[cheapest[v]].K, "active");
            }
            int merged = _members.Count;
            _members.Add(group);
            Contractions++;
            var contracted = new List<LevelEdge>();
            foreach (var e in edges)
            {
                if (inside[e.U] && inside[e.V])
                {
                    if (State[e.K] != "active")
                    {
                        Paint(e.K, "rejected"); // inside the cycle: it can never be needed
                    }
                }
                else if (inside[e.V])
                {
                    int reduced = e.W - edges[cheapest[e.V]].W;
                    if (reduced != e.W)
                    {
                        _g.SetWeight(Tail[e.K], Head[e.K], reduced);
                    }
                    contracted.Add(e with { V = merged, W = reduced });
                }
                else if (inside[e.U])
                {
                    contracted.Add(e with { U = merged });
                }
                else
                {
                    contracted.Add(e);
                }
            }
            foreach (int v in cycle)
            {
                foreach (int x in _members[v])
                {
                    Taken[x] += edges[cheapest[v]].W;
                    _g.SetValue(x, Taken[x]);
                }
            }
            var rest = nodes.Where(v => !inside[v]).ToList();
            rest.Add(merged);

            List<int>? chosen = Solve(rest, contracted, depth + 1);
            if (chosen is null)
            {
                _t.Exit();
                return null;
            }
            // Expand: exactly one chosen edge enters the cycle. At the node where it enters, it
            // replaces that node's own choice; every other edge of the cycle stays.
            int[] headHere = new int[Original.Count];
            foreach (var e in edges)
            {
                headHere[e.K] = e.V;
            }
            int entry = chosen.First(k => inside[headHere[k]]);
            int dropped = edges[cheapest[headHere[entry]]].K;
            _t.Note($"Expand {Names(group)}: {_g.Label(Tail[entry])} → {_g.Label(Head[entry])} enters it, "
                + $"so {_g.Label(Tail[dropped])} → {_g.Label(Head[dropped])} leaves the cycle");
            Paint(dropped, "rejected");
            _t.Exit();
            foreach (int v in cycle)
            {
                if (edges[cheapest[v]].K != dropped)
                {
                    chosen.Add(edges[cheapest[v]].K);
                }
            }
            return chosen;
        }

        /// <summary>Follow each node's chosen edge backwards. Return the nodes of the first cycle met, in edge order, or none.</summary>
        private List<int> FindCycle(List<int> nodes, int[] parent)
        {
            int[] walk = new int[_members.Count]; // which walk first reached each node
            Array.Fill(walk, -1);
            for (int number = 0; number < nodes.Count; number++)
            {
                int v = nodes[number];
                while (v != _root && walk[v] == -1)
                {
                    walk[v] = number;
                    v = parent[v];
                }
                if (v != _root && walk[v] == number)
                {
                    var cycle = new List<int> { v };
                    for (int u = parent[v]; u != v; u = parent[u])
                    {
                        cycle.Add(u);
                    }
                    cycle.Reverse();
                    return cycle;
                }
            }
            return [];
        }
    }

    /// <summary>
    /// Return the edges (indices in input order) of a cheapest arborescence rooted at `root`, or null
    /// if some node cannot be reached, and how many cycles were contracted.
    /// </summary>
    public static (List<int>? Chosen, int Contractions) MinArborescence(TracedGraph g, Tracer t, int root)
    {
        var a = new Arborescence(g, t, root);
        g.MarkNode(root, "pivot");
        var edges = Enumerable.Range(0, a.Original.Count).Select(k => new LevelEdge(a.Tail[k], a.Head[k], a.Original[k], k)).ToList();
        List<int>? chosen = a.Solve(Enumerable.Range(0, g.Size).ToList(), edges, 0);
        if (chosen is null)
        {
            return (null, a.Contractions);
        }

        // Show the answer on the original weights.
        for (int u = 0; u < g.Size; u++)
        {
            if (a.Taken[u] > 0)
            {
                g.SetValue(u, null);
            }
        }
        for (int k = 0; k < a.Original.Count; k++)
        {
            if ((int)g.Weight(a.Tail[k], a.Head[k]) != a.Original[k])
            {
                g.SetWeight(a.Tail[k], a.Head[k], a.Original[k]);
            }
        }
        bool[] inAnswer = new bool[a.Original.Count];
        int total = 0;
        foreach (int k in chosen)
        {
            inAnswer[k] = true;
            total += a.Original[k];
        }
        for (int k = 0; k < a.Original.Count; k++)
        {
            if (inAnswer[k])
            {
                a.Paint(k, "tree");
            }
            else if (a.State[k] != "rejected")
            {
                a.Paint(k, "idle");
            }
        }
        t.Set("total weight", total);
        chosen.Sort();
        return (chosen, a.Contractions);
    }

    public static void Run(JsonElement input, Tracer t) =>
        MinArborescence(t.Graph("g", input.GetProperty("graph")), t, input.GetProperty("root").GetInt32());
}
