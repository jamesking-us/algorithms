// A van Emde Boas tree: a set of integers below u split into sqrt(u) clusters of sqrt(u), plus a summary of which clusters are in use, so insert and successor take O(log log u).
using System.Text.Json;
using Algoviz;

namespace Topics.Trees;

public sealed class VanEmdeBoasTree
{
    /// <summary>
    /// One van Emde Boas structure over the universe 0..u-1, u = 2, 4, 16, 256, ...
    /// Its box shows its minimum and maximum (one number if they are equal, none if it is empty).
    /// The minimum is kept only here; every other value x is also in cluster high(x), as low(x).
    /// The summary is a structure over 0..sqrt(u)-1 holding the numbers of the clusters in use.
    /// Clusters and the summary are made the first time something goes into them.
    /// </summary>
    private sealed class Veb
    {
        public readonly int U;
        public readonly int RootU = 2; // sqrt(u): u is 2 to the power of a power of two
        public readonly TracedNode Box;
        public Veb? Summary;
        public readonly Veb?[] Clusters;

        public Veb(TracedNodes nodes, int u)
        {
            U = u;
            while (RootU * RootU < u)
            {
                RootU *= RootU;
            }
            Box = nodes.CreateKeys([]);
            Box.Note($"u={u}");
            Clusters = u > 2 ? new Veb?[RootU] : [];
        }

        public bool Empty => Box.KeyCount == 0;

        public int Minimum() => Box.Key(0);

        public int Maximum() => Box.Key(Box.KeyCount - 1);

        public void SetMinMax(int lo, int hi) => Box.SetKeys(lo == hi ? new[] { lo } : new[] { lo, hi });

        /// <summary>Which cluster x belongs to.</summary>
        public int High(int x) => x / RootU;

        /// <summary>Where x is within its cluster.</summary>
        public int Low(int x) => x % RootU;

        public int Index(int high, int low) => high * RootU + low;
    }

    private readonly Tracer _t;
    private readonly TracedNodes _nodes;
    private readonly Veb _root;
    private readonly List<TracedNode> _marked = []; // boxes the last operation visited

    public VanEmdeBoasTree(Tracer t, int universe)
    {
        _t = t;
        _nodes = t.Nodes("tree", "tree");
        _root = new Veb(_nodes, universe);
        _nodes.Pointer("root", _root.Box);
    }

    public void Insert(int x)
    {
        ClearMarks();
        _t.Note($"Insert {x}");
        Insert(_root, x);
    }

    private void Insert(Veb v, int x)
    {
        Visit(v);
        if (v.Empty)
        {
            v.SetMinMax(x, x); // an empty structure takes x as its minimum and maximum, and nothing below changes
            return;
        }
        int lo = v.Minimum();
        int hi = v.Maximum();
        if (x == lo || x == hi)
        {
            return; // already in the set
        }
        if (x < lo)
        {
            _t.Note($"{x} is the new minimum here; the old minimum, {lo}, goes down instead");
            v.SetMinMax(x, hi);
            x = lo;
        }
        if (v.U > 2)
        {
            int h = v.High(x);
            Veb cluster = ClusterOf(v, h);
            if (cluster.Empty)
            {
                // The only recursive call that does real work: the cluster's own insert is O(1).
                _t.Note($"{x} goes to cluster {h} as {v.Low(x)}. The cluster is empty: record {h} in the summary");
                Insert(SummaryOf(v), h);
                Visit(cluster);
                cluster.SetMinMax(v.Low(x), v.Low(x));
            }
            else
            {
                _t.Note($"{x} goes to cluster {h} as {v.Low(x)}");
                Insert(cluster, v.Low(x));
            }
        }
        if (x > hi)
        {
            int lowest = v.Minimum();
            v.SetMinMax(lowest, x);
        }
    }

    /// <summary>Cluster h of v, made now if it has never been used.</summary>
    private Veb ClusterOf(Veb v, int h)
    {
        Veb? cluster = v.Clusters[h];
        if (cluster == null)
        {
            cluster = new Veb(_nodes, v.RootU);
            v.Clusters[h] = cluster;
            v.Box.SetChild($"c{h}", cluster.Box);
        }
        return cluster;
    }

    private Veb SummaryOf(Veb v)
    {
        if (v.Summary == null)
        {
            v.Summary = new Veb(_nodes, v.RootU);
            v.Box.SetChild("summary", v.Summary.Box);
        }
        return v.Summary;
    }

    /// <summary>The smallest value in the set that is larger than x, or null.</summary>
    public int? Successor(int x)
    {
        ClearMarks();
        _t.Note($"Successor of {x}");
        int? found = Successor(_root, x);
        _t.Set("successor", found.HasValue ? (object)found.Value : "none");
        return found;
    }

    private int? Successor(Veb v, int x)
    {
        Visit(v);
        if (v.Empty)
        {
            return null;
        }
        if (v.U == 2)
        {
            return x == 0 && v.Maximum() == 1 ? 1 : null;
        }
        int lo = v.Minimum();
        if (x < lo)
        {
            _t.Note($"{x} is below the minimum here: the answer is the minimum, {lo}");
            return lo;
        }
        int h = v.High(x);
        int l = v.Low(x);
        Veb? cluster = v.Clusters[h];
        if (cluster != null && !cluster.Empty)
        {
            Visit(cluster);
            if (l < cluster.Maximum())
            {
                // The answer is in x's own cluster: one recursive call, and the summary is not needed.
                _t.Note($"{x} is {l} in cluster {h}, below the cluster's maximum: look inside the cluster");
                int offset = Successor(cluster, l)!.Value;
                return v.Index(h, offset);
            }
        }
        // Otherwise it is the minimum of the next cluster in use, which the summary knows.
        _t.Note($"Nothing after {x} in cluster {h}: ask the summary for the next cluster in use");
        if (v.Summary == null)
        {
            return null;
        }
        int? nextCluster = Successor(v.Summary, h);
        if (nextCluster == null)
        {
            return null;
        }
        Veb next = v.Clusters[nextCluster.Value]!;
        Visit(next);
        _t.Note($"The answer is the minimum of cluster {nextCluster.Value}");
        int lowest = next.Minimum();
        return v.Index(nextCluster.Value, lowest);
    }

    private void Visit(Veb v)
    {
        if (!_marked.Contains(v.Box))
        {
            v.Box.Mark("active");
            _marked.Add(v.Box);
        }
    }

    private void ClearMarks()
    {
        foreach (TracedNode box in _marked)
        {
            box.Mark("idle");
        }
        _marked.Clear();
    }

    private static void Apply(VanEmdeBoasTree tree, JsonElement operation)
    {
        string name = operation[0].GetString()!;
        switch (name)
        {
            case "insert":
                tree.Insert(operation[1].GetInt32());
                break;
            case "successor":
                tree.Successor(operation[1].GetInt32());
                break;
        }
    }

    public static void Run(JsonElement input, Tracer t)
    {
        var tree = new VanEmdeBoasTree(t, input.GetProperty("universe").GetInt32());
        foreach (JsonElement operation in input.GetProperty("operations").EnumerateArray())
        {
            Apply(tree, operation);
        }
    }
}
