// Bron-Kerbosch with pivoting: list every maximal clique of an undirected graph.
using System.Text.Json;
using Algoviz;

namespace Topics.Graphs;

/// <summary>The recursive search. Sets of nodes are lists in increasing node order.</summary>
public sealed class BronKerbosch
{
    private readonly TracedGraph _g;
    private readonly Tracer _t;
    private readonly TracedText _found;
    private readonly bool[,] _adjacent;
    private readonly string[] _shown; // the mark each node has on screen

    /// <summary>The maximal cliques in the order they were found.</summary>
    public List<List<int>> Cliques { get; } = [];

    public BronKerbosch(TracedGraph g, Tracer t, TracedText found)
    {
        _g = g;
        _t = t;
        _found = found;
        _adjacent = new bool[g.Size, g.Size];
        foreach (var (u, v, _) in g.Edges)
        {
            _adjacent[u, v] = true;
            _adjacent[v, u] = true;
        }
        _shown = Enumerable.Repeat("idle", g.Size).ToArray();
    }

    /// <summary>Colour the nodes of R, P and X and the pivot, changing only the marks that differ.</summary>
    private void Show(List<int> r, List<int> p, List<int> x, int pivot)
    {
        for (int v = 0; v < _g.Size; v++)
        {
            string state;
            if (v == pivot)
            {
                state = "pivot";
            }
            else if (r.Contains(v))
            {
                state = "path";
            }
            else if (p.Contains(v))
            {
                state = "frontier";
            }
            else if (x.Contains(v))
            {
                state = "rejected";
            }
            else
            {
                state = "idle";
            }
            if (_shown[v] != state)
            {
                _shown[v] = state;
                _g.MarkNode(v, state);
            }
        }
    }

    private string Names(List<int> nodes) => "{" + string.Join(", ", nodes.Select(_g.Label)) + "}";

    /// <summary>The node of P or X with the most neighbours in P (the first in node order on a tie).</summary>
    private int ChoosePivot(List<int> p, List<int> x)
    {
        int pivot = -1;
        int most = -1;
        foreach (int u in p.Concat(x).Order())
        {
            int count = 0;
            foreach (int v in p)
            {
                if (_adjacent[u, v])
                {
                    count += 1;
                }
            }
            if (count > most)
            {
                pivot = u;
                most = count;
            }
        }
        return pivot;
    }

    /// <summary>
    /// Report every maximal clique that contains all of R, some of P and none of X.
    /// R is a clique; P holds the nodes that could extend it and X those that could too but whose
    /// cliques have all been reported already.
    /// </summary>
    public void Expand(List<int> r, List<int> p, List<int> x)
    {
        _t.Enter("expand", [("R", Names(r)), ("P", Names(p)), ("X", Names(x))]);
        if (p.Count == 0 && x.Count == 0)
        {
            Show(r, p, x, -1);
            Cliques.Add([.. r]);
            foreach (int v in r)
            {
                _g.MarkNode(v, "done");
                _shown[v] = "done";
            }
            _found.Append("{" + string.Join(",", r.Select(_g.Label)) + "} ");
        }
        else if (p.Count == 0)
        {
            Show(r, p, x, -1); // everything that could extend R is in X: these cliques were reported already
        }
        else
        {
            int pivot = ChoosePivot(p, x);
            Show(r, p, x, pivot);
            // Every maximal clique contains the pivot or one of its non-neighbours, so branching on those is enough.
            foreach (int v in p.Where(c => !_adjacent[pivot, c]).ToList())
            {
                Expand([.. r.Append(v).Order()], p.Where(w => _adjacent[v, w]).ToList(), x.Where(w => _adjacent[v, w]).ToList());
                p = p.Where(w => w != v).ToList();
                x = [.. x.Append(v).Order()];
                Show(r, p, x, pivot);
            }
        }
        _t.Exit();
    }

    /// <summary>Return every maximal clique, each as a list of nodes in increasing order, in the order they are found.</summary>
    public static List<List<int>> MaximalCliques(TracedGraph g, Tracer t)
    {
        var finder = new BronKerbosch(g, t, t.Text("cliques", ""));
        finder.Expand([], Enumerable.Range(0, g.Size).ToList(), []);
        return finder.Cliques;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("path", "In R (the clique)");
        t.Legend("frontier", "In P (candidates)");
        t.Legend("rejected", "In X (excluded)");
        t.Legend("done", "Maximal clique");
        MaximalCliques(t.Graph("g", input.GetProperty("graph")), t);
    }
}
