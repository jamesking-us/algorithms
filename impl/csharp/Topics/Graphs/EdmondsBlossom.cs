// Edmonds' blossom algorithm: a largest matching in any graph, shrinking odd cycles so that augmenting paths can be found.
using System.Text.Json;
using Algoviz;

namespace Topics.Graphs;

/// <summary>
/// An undirected graph and a matching in it, grown one augmenting path at a time.
/// A search from a free root builds a tree of alternating paths. Even nodes are an even number of
/// steps from the root (the root itself, and nodes reached along a matched edge); odd nodes are
/// reached along an unmatched edge. An edge between two even nodes closes an odd cycle, a blossom:
/// every node on it can be reached with an even number of steps one way round or the other, so the
/// whole cycle is treated as one even node, its base. <c>_base[v]</c> is the base of the outermost blossom
/// holding v, and <c>_parent</c> remembers how to walk round it when the path is finally flipped.
/// </summary>
public sealed class EdmondsBlossom
{
    private readonly TracedGraph _g;
    private readonly Tracer _t;
    private readonly int[] _parent; // an odd node's predecessor on the alternating path back to the root
    private readonly int[] _base;
    private readonly bool[] _even;
    private readonly bool[] _inBlossom;
    private int _root = -1;
    private readonly TracedQueue _queue;
    private readonly string[] _nodeShown;
    private readonly string[,] _edgeShown;

    /// <summary>Each node's partner, or -1 if it is free.</summary>
    public int[] Match { get; }

    public EdmondsBlossom(TracedGraph g, Tracer t)
    {
        _g = g;
        _t = t;
        int n = g.Size;
        Match = Enumerable.Repeat(-1, n).ToArray();
        _parent = Enumerable.Repeat(-1, n).ToArray();
        _base = Enumerable.Range(0, n).ToArray();
        _even = new bool[n];
        _inBlossom = new bool[n];
        _queue = t.Queue("queue", of: "g");
        _nodeShown = Enumerable.Repeat("idle", n).ToArray();
        _edgeShown = new string[n, n];
        for (int u = 0; u < n; u++)
        {
            for (int v = 0; v < n; v++)
            {
                _edgeShown[u, v] = "idle";
            }
        }
    }

    // -- what the picture shows ----------------------------------------------------------------

    /// <summary>Mark node v by its role in the search, if that changed.</summary>
    private void Paint(int v)
    {
        string state;
        if (v == _root)
        {
            state = "pivot";
        }
        else if (_inBlossom[v])
        {
            state = "target";
        }
        else if (_even[v])
        {
            state = "frontier";
        }
        else if (_parent[v] != -1)
        {
            state = "visited";
        }
        else if (Match[v] != -1)
        {
            state = "path";
        }
        else
        {
            state = "idle";
        }
        if (_nodeShown[v] != state)
        {
            _nodeShown[v] = state;
            _g.MarkNode(v, state);
        }
    }

    private void PaintEdge(int u, int v, string state)
    {
        if (_edgeShown[u, v] != state)
        {
            _edgeShown[u, v] = state;
            _edgeShown[v, u] = state;
            _g.MarkEdge(u, v, state);
        }
    }

    private string Names(List<int> nodes) => string.Join(" ", nodes.Select(_g.Label));

    // -- the search ----------------------------------------------------------------------------

    /// <summary>The base where the tree paths from two even nodes back to the root first meet.</summary>
    private int CommonBase(int a, int b)
    {
        bool[] seen = new bool[_g.Size];
        while (true)
        {
            a = _base[a];
            seen[a] = true;
            if (Match[a] == -1)
            {
                break; // a is the root
            }
            a = _parent[Match[a]];
        }
        while (true)
        {
            b = _base[b];
            if (seen[b])
            {
                return b;
            }
            b = _parent[Match[b]];
        }
    }

    /// <summary>
    /// Walk from even node v up to the base <c>top</c>, flagging the blossoms passed.
    /// Each odd node on the way gets <c>child</c> as its new parent, so that later a path can leave it
    /// in the other direction round the cycle.
    /// </summary>
    private void MarkCycle(int v, int top, int child, bool[] cycle)
    {
        while (_base[v] != top)
        {
            cycle[_base[v]] = true;
            cycle[_base[Match[v]]] = true;
            _parent[v] = child;
            child = Match[v];
            v = _parent[Match[v]];
        }
    }

    /// <summary>Edge v-w joins two even nodes: shrink the odd cycle it closes into one blossom.</summary>
    private void Shrink(int v, int w)
    {
        int n = _g.Size;
        int top = CommonBase(v, w);
        bool[] cycle = new bool[n];
        MarkCycle(v, top, w, cycle);
        MarkCycle(w, top, v, cycle);
        PaintEdge(v, w, "target");
        for (int i = 0; i < n; i++)
        {
            if (cycle[_base[i]])
            {
                _base[i] = top;
                if (!_even[i])
                {
                    _even[i] = true; // an odd node of the blossom can now be left by an unmatched edge
                    _queue.Push(i);
                }
            }
        }
        var members = Enumerable.Range(0, n).Where(i => _base[i] == top).ToList();
        foreach (int i in members)
        {
            _inBlossom[i] = true;
            Paint(i);
        }
        _t.Note($"Odd cycle: blossom {Names(members)} shrinks into its base {_g.Label(top)}, an even node");
    }

    /// <summary>Search from a free root. Returns the free node an augmenting path reaches, or -1.</summary>
    private int FindPath(int root)
    {
        _root = root;
        _even[root] = true;
        Paint(root);
        _queue.Push(root);
        while (!_queue.IsEmpty)
        {
            int v = _queue.Pop();
            _g.MarkNode(v, "active");
            _nodeShown[v] = "active";
            foreach (int w in _g.Neighbors(v))
            {
                if (_base[v] == _base[w] || Match[v] == w)
                {
                    continue; // inside one blossom, or the matched edge already in the tree
                }
                if (w == root || (Match[w] != -1 && _parent[Match[w]] != -1))
                {
                    Shrink(v, w); // w is even too
                }
                else if (_parent[w] == -1)
                {
                    _parent[w] = v;
                    PaintEdge(v, w, "tree");
                    Paint(w);
                    if (Match[w] == -1)
                    {
                        while (!_queue.IsEmpty)
                        {
                            _queue.Pop();
                        }
                        return w;
                    }
                    int partner = Match[w];
                    _even[partner] = true;
                    Paint(partner);
                    _queue.Push(partner);
                }
            }
            Paint(v);
        }
        return -1;
    }

    /// <summary>Flip every edge on the path from the root to the free node <c>end</c>.</summary>
    private void Augment(int end)
    {
        var path = new List<int>();
        for (int v = end; v != -1; v = Match[_parent[v]])
        {
            path.Add(v);
            path.Add(_parent[v]);
        }
        _t.Note($"Augmenting path {Names(path)}: every edge on it changes sides");
        int x = end;
        while (x != -1)
        {
            int previous = _parent[x];
            int after = Match[previous];
            if (after != -1)
            {
                PaintEdge(previous, after, "idle");
            }
            Match[x] = previous;
            Match[previous] = x;
            PaintEdge(x, previous, "path");
            x = after;
        }
    }

    /// <summary>Forget the search: only the matching stays on screen.</summary>
    private void Reset()
    {
        int n = _g.Size;
        _root = -1;
        for (int v = 0; v < n; v++)
        {
            _parent[v] = -1;
            _base[v] = v;
            _even[v] = false;
            _inBlossom[v] = false;
        }
        for (int v = 0; v < n; v++)
        {
            Paint(v);
        }
        foreach (var (u, v, _) in _g.Edges)
        {
            PaintEdge(u, v, Match[u] == v ? "path" : "idle");
        }
    }

    /// <summary>Start from the given matched pairs and search from every free node. Returns the number of pairs.</summary>
    public int Grow(List<int[]> start)
    {
        foreach (int[] pair in start)
        {
            Match[pair[0]] = pair[1];
            Match[pair[1]] = pair[0];
            PaintEdge(pair[0], pair[1], "path");
        }
        for (int v = 0; v < _g.Size; v++)
        {
            Paint(v);
        }
        int pairs = start.Count;
        _t.Set("pairs", pairs);
        for (int root = 0; root < _g.Size; root++)
        {
            if (Match[root] == -1)
            {
                int end = FindPath(root);
                if (end != -1)
                {
                    Augment(end);
                    pairs += 1;
                    _t.Set("pairs", pairs);
                }
                else
                {
                    _t.Note($"No augmenting path starts at {_g.Label(root)}: it stays free");
                }
                Reset();
            }
        }
        return pairs;
    }

    /// <summary>Return each node's partner in a largest matching (-1 if it has none), starting from the pairs given.</summary>
    public static int[] MaximumMatching(TracedGraph g, Tracer t, List<int[]> start)
    {
        var blossom = new EdmondsBlossom(g, t);
        blossom.Grow(start);
        return blossom.Match;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("pivot", "Root");
        t.Legend("frontier", "Even");
        t.Legend("visited", "Odd");
        t.Legend("target", "Blossom");
        t.Legend("path", "Matched");
        TracedGraph g = t.Graph("g", input.GetProperty("graph"));
        var start = input.GetProperty("matching").EnumerateArray()
            .Select(pair => pair.EnumerateArray().Select(x => x.GetInt32()).ToArray()).ToList();
        MaximumMatching(g, t, start);
    }
}
