// Hopcroft-Karp: a largest matching in a bipartite graph, growing along many shortest augmenting paths per phase.
using System.Text.Json;
using Algoviz;

namespace Topics.Graphs;

/// <summary>
/// A bipartite graph whose first <c>left</c> nodes are the left side, and a matching in it.
/// Every edge joins a left node to a right node. The matching starts empty.
/// </summary>
public sealed class HopcroftKarpMatching
{
    private readonly TracedGraph _g;
    private readonly Tracer _t;
    private readonly int _left;
    private readonly List<int>[] _adj; // the right nodes beside each left node
    private readonly int[] _layer; // the node's layer in this phase, or -1 if it has none or is used up
    private int _size;

    /// <summary>The node each node is matched with, or -1 if it is free.</summary>
    public int[] Mate { get; }

    public HopcroftKarpMatching(TracedGraph g, Tracer t, int left)
    {
        _g = g;
        _t = t;
        _left = left;
        _adj = new List<int>[left];
        for (int u = 0; u < left; u++)
        {
            _adj[u] = [];
        }
        foreach (var (u, v, _) in g.Edges)
        {
            _adj[Math.Min(u, v)].Add(Math.Max(u, v));
        }
        Mate = new int[g.Size];
        Array.Fill(Mate, -1);
        _layer = new int[g.Size];
        Array.Fill(_layer, -1);
    }

    /// <summary>
    /// Breadth-first search from every free left node at once. It goes right along edges outside the
    /// matching and comes back left along edges in it, one layer at a time, and stops at the first
    /// layer that holds a free right node. Returns whether there is one: if so, the layers contain
    /// every shortest augmenting path.
    /// </summary>
    private bool FindLayers()
    {
        int n = _g.Size;
        bool[] shown = new bool[n];
        for (int x = 0; x < n; x++)
        {
            shown[x] = _layer[x] != -1;
        }
        Array.Fill(_layer, -1);
        var frontier = new List<int>();
        for (int u = 0; u < _left; u++)
        {
            if (Mate[u] == -1)
            {
                _layer[u] = 0;
                _g.SetValue(u, 0);
                frontier.Add(u);
            }
        }

        bool found = false;
        int depth = 0;
        while (frontier.Count > 0 && !found)
        {
            var reached = new List<int>(); // the matched right nodes of the next layer
            foreach (int u in frontier)
            {
                foreach (int v in _adj[u])
                {
                    if (_layer[v] == -1)
                    {
                        _g.Inspect(u, v);
                        _layer[v] = depth + 1;
                        _g.SetValue(v, depth + 1);
                        if (Mate[v] == -1)
                        {
                            found = true;
                        }
                        else
                        {
                            reached.Add(v);
                        }
                    }
                }
            }
            frontier = [];
            if (!found)
            {
                foreach (int v in reached)
                {
                    int u = Mate[v]; // the only way on from a matched right node is back along its matched edge
                    _g.Inspect(v, u);
                    _layer[u] = depth + 2;
                    _g.SetValue(u, depth + 2);
                    frontier.Add(u);
                }
            }
            depth += 2;
        }

        for (int x = 0; x < n; x++)
        {
            if (shown[x] && _layer[x] == -1)
            {
                _g.SetValue(x, null);
            }
        }
        return found;
    }

    /// <summary>Take x out of the layers: no other path of this phase may pass through it.</summary>
    private void Use(int x)
    {
        _layer[x] = -1;
        _g.SetValue(x, null);
    }

    /// <summary>
    /// Depth-first search from left node u for a free right node, gaining one layer at every step.
    /// On the way back, every edge of the path changes sides: u takes the right node it stepped to,
    /// and that node's old partner has already taken another.
    /// </summary>
    private bool Augment(int u)
    {
        _t.Enter("augment", [("node", _g.Label(u))]);
        foreach (int v in _adj[u])
        {
            if (_layer[v] == _layer[u] + 1)
            {
                _g.MarkEdge(u, v, "tree");
                int partner = Mate[v];
                if (partner == -1)
                {
                    _g.MarkNode(v, "done"); // a free right node: the path ends here
                }
                // A matched right node leads on only along its matched edge, and only to the next layer.
                if (partner == -1 || (_layer[partner] == _layer[v] + 1 && Augment(partner)))
                {
                    if (partner != -1)
                    {
                        _g.MarkEdge(partner, v, "idle"); // no longer in the matching
                    }
                    Mate[u] = v;
                    Mate[v] = u;
                    _g.MarkEdge(u, v, "path");
                    Use(v);
                    Use(u);
                    _t.Exit();
                    return true;
                }
                _g.MarkEdge(u, v, "idle");
                Use(v); // nothing beyond v: no later search needs to try it
            }
        }
        Use(u);
        _t.Exit();
        return false;
    }

    /// <summary>Run phases until no augmenting path is left. Returns the number of phases.</summary>
    public int Grow()
    {
        int phases = 0;
        _t.Set("matched", 0);
        while (FindLayers())
        {
            phases++;
            _t.Set("phase", phases);
            for (int u = 0; u < _left; u++)
            {
                if (Mate[u] == -1 && Augment(u))
                {
                    _g.MarkNode(u, "done");
                    _size++;
                    _t.Set("matched", _size);
                }
            }
        }
        return phases;
    }

    /// <summary>
    /// Say why the matching cannot grow. Returns the left nodes the last search reached. If some left
    /// node is free, those nodes have fewer neighbours than there are of them.
    /// </summary>
    public List<int> Explain()
    {
        var crowd = new List<int>();
        for (int u = 0; u < _left; u++)
        {
            if (_layer[u] != -1)
            {
                crowd.Add(u);
            }
        }
        if (crowd.Count == 0)
        {
            if (2 * _left == _g.Size)
            {
                _t.Note("Every node is matched: the matching is perfect");
            }
            else
            {
                _t.Note("Every left node is matched, so no larger matching exists");
            }
            return crowd;
        }
        var beside = new List<int>();
        for (int v = _left; v < _g.Size; v++)
        {
            if (_layer[v] != -1)
            {
                beside.Add(v);
            }
        }
        foreach (int u in crowd)
        {
            _g.MarkNode(u, "target");
        }
        _t.Note($"No free right node can be reached, so no larger matching exists. On the left, {Names(crowd)} "
            + $"can be matched only with {Names(beside)}: {crowd.Count} into {beside.Count} does not go");
        return crowd;
    }

    /// <summary>The labels of the nodes as a phrase: "a", "a and b", "a, b and c"; "nothing" if there are none.</summary>
    private string Names(List<int> nodes)
    {
        var labels = nodes.Select(_g.Label).ToList();
        return labels.Count switch
        {
            0 => "nothing",
            1 => labels[0],
            _ => string.Join(", ", labels.Take(labels.Count - 1)) + " and " + labels[^1],
        };
    }

    /// <summary>
    /// Return each node's partner (-1 if it has none), the number of phases, and the left set that
    /// shows the matching is maximum.
    /// </summary>
    public static (int[] Mate, int Phases, List<int> Crowd) MaximumMatching(TracedGraph g, Tracer t, int left)
    {
        var matching = new HopcroftKarpMatching(g, t, left);
        int phases = matching.Grow();
        List<int> crowd = matching.Explain();
        return (matching.Mate, phases, crowd);
    }

    public static void Run(JsonElement input, Tracer t) =>
        MaximumMatching(t.Graph("g", input.GetProperty("graph")), t, input.GetProperty("left").GetInt32());
}
