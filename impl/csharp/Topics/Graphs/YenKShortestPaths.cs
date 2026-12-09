// Yen's algorithm: the k cheapest loopless paths from a source to a target, each new one a detour from one found before.
using System.Text.Json;
using Algoviz;

namespace Topics.Graphs;

public static class YenKShortestPaths
{
    /// <summary>
    /// Dijkstra's algorithm on what is left of the graph: the cheapest path from source to target, or an empty list.
    /// The next node to settle is the unsettled one with the smallest distance, the lower number on a tie.
    /// </summary>
    private static List<int> CheapestPath(TracedGraph g, int source, int target, bool[] removedNode, bool[,] removedEdge)
    {
        int n = g.Size;
        double[] dist = Enumerable.Repeat(double.PositiveInfinity, n).ToArray();
        int[] parent = Enumerable.Repeat(-1, n).ToArray();
        bool[] done = new bool[n];
        dist[source] = 0;
        while (true)
        {
            int u = -1;
            for (int v = 0; v < n; v++)
            {
                if (!done[v] && !removedNode[v] && dist[v] < double.PositiveInfinity && (u == -1 || dist[v] < dist[u]))
                {
                    u = v;
                }
            }
            if (u == -1 || u == target)
            {
                break;
            }
            done[u] = true;
            foreach (int v in g.Neighbors(u))
            {
                if (removedNode[v] || removedEdge[u, v])
                {
                    continue;
                }
                double candidate = dist[u] + g.Weight(u, v);
                if (candidate < dist[v])
                {
                    dist[v] = candidate;
                    parent[v] = u;
                }
            }
        }
        if (double.IsPositiveInfinity(dist[target]))
        {
            return [];
        }
        var path = new List<int> { target };
        while (path[^1] != source)
        {
            path.Add(parent[path[^1]]);
        }
        path.Reverse();
        return path;
    }

    public static int PathCost(TracedGraph g, List<int> path)
    {
        double total = 0;
        for (int i = 0; i < path.Count - 1; i++)
        {
            total += g.Weight(path[i], path[i + 1]);
        }
        return (int)total;
    }

    /// <summary>The path as its node labels, e.g. "C-E-F-H (cost 5)".</summary>
    private static string Describe(TracedGraph g, List<int> path) =>
        string.Join("-", path.Select(g.Label)) + $" (cost {PathCost(g, path)})";

    private sealed class Yen
    {
        private readonly TracedGraph _g;
        private readonly Tracer _t;
        public readonly List<List<int>> Found = []; // the paths found so far, cheapest first
        public readonly List<List<int>> Candidates = []; // every candidate ever offered: its number is its place here
        public readonly TracedPriorityQueue Queue;
        private readonly bool[,] _inFound; // edges on a path found so far

        public Yen(TracedGraph g, Tracer t)
        {
            _g = g;
            _t = t;
            Queue = t.PriorityQueue("candidates");
            _inFound = new bool[g.Size, g.Size];
        }

        public void Accept(List<int> path)
        {
            Found.Add(path);
            for (int i = 0; i < path.Count - 1; i++)
            {
                _inFound[path[i], path[i + 1]] = true;
                if (!_g.Directed)
                {
                    _inFound[path[i + 1], path[i]] = true;
                }
                _g.MarkEdge(path[i], path[i + 1], "path");
            }
            _t.Set($"path {Found.Count}", Describe(_g, path));
        }

        /// <summary>Put an edge back as it was: part of a path found, or plain.</summary>
        private void Restore(int u, int v) => _g.MarkEdge(u, v, _inFound[u, v] ? "path" : "idle");

        /// <summary>Leave the previous path at its node i, and find the cheapest way to the target that is not a path found already.</summary>
        public void Spur(List<int> previous, int i, int target)
        {
            int n = _g.Size;
            List<int> root = previous.GetRange(0, i + 1);
            int spurNode = previous[i];
            bool[] removedNode = new bool[n];
            bool[,] removedEdge = new bool[n, n];
            // The root path may not be crossed again, and no found path that shares the root may be followed onwards.
            foreach (int v in root.Take(root.Count - 1))
            {
                removedNode[v] = true;
            }
            foreach (List<int> path in Found)
            {
                if (path.Count > i + 1 && path.Take(i + 1).SequenceEqual(root))
                {
                    removedEdge[path[i], path[i + 1]] = true;
                }
            }

            _g.MarkNode(spurNode, "pivot");
            for (int k = 0; k < i; k++)
            {
                _g.MarkNode(root[k], "rejected");
                _g.MarkEdge(root[k], root[k + 1], "tree");
            }
            var removed = new List<(int U, int V)>();
            for (int u = 0; u < n; u++)
            {
                for (int v = 0; v < n; v++)
                {
                    if (removedEdge[u, v])
                    {
                        removed.Add((u, v));
                    }
                }
            }
            foreach ((int u, int v) in removed)
            {
                _g.MarkEdge(u, v, "rejected");
            }

            List<int> detour = CheapestPath(_g, spurNode, target, removedNode, removedEdge);
            if (detour.Count > 0)
            {
                for (int k = 0; k < detour.Count - 1; k++)
                {
                    _g.MarkEdge(detour[k], detour[k + 1], "frontier");
                }
                List<int> whole = [.. root.Take(root.Count - 1), .. detour];
                if (Candidates.Any(candidate => candidate.SequenceEqual(whole)))
                {
                    _t.Note($"Spur from {_g.Label(spurNode)} gives {Describe(_g, whole)} again: it is already a candidate");
                }
                else
                {
                    Candidates.Add(whole);
                    Queue.Push(Candidates.Count, PathCost(_g, whole));
                    _t.Note($"Spur from {_g.Label(spurNode)}: candidate {Candidates.Count} is {Describe(_g, whole)}");
                }
                for (int k = 0; k < detour.Count - 1; k++)
                {
                    Restore(detour[k], detour[k + 1]);
                }
            }
            else
            {
                _t.Note($"Spur from {_g.Label(spurNode)}: with those edges removed the target cannot be reached");
            }

            foreach ((int u, int v) in removed)
            {
                Restore(u, v);
            }
            for (int k = 0; k < i; k++)
            {
                _g.MarkNode(root[k], "idle");
                Restore(root[k], root[k + 1]);
            }
            _g.MarkNode(spurNode, "idle");
        }
    }

    /// <summary>Return up to k loopless paths from source to target, cheapest first.</summary>
    public static List<List<int>> FindPaths(TracedGraph g, Tracer t, int source, int target, int k)
    {
        var search = new Yen(g, t);
        g.MarkNode(target, "target");
        List<int> first = CheapestPath(g, source, target, new bool[g.Size], new bool[g.Size, g.Size]);
        if (first.Count == 0)
        {
            t.Note("The target cannot be reached at all");
            return search.Found;
        }
        search.Accept(first);
        while (search.Found.Count < k)
        {
            List<int> previous = search.Found[^1];
            for (int i = 0; i < previous.Count - 1; i++)
            {
                search.Spur(previous, i, target);
            }
            if (search.Queue.IsEmpty)
            {
                t.Note($"No candidates are left: there are only {search.Found.Count} loopless paths");
                break;
            }
            int best = search.Queue.Pop();
            search.Accept(search.Candidates[best - 1]);
        }
        return search.Found;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("pivot", "Spur node");
        t.Legend("tree", "Root path");
        t.Legend("rejected", "Removed");
        t.Legend("frontier", "Detour");
        t.Legend("path", "Path found");
        TracedGraph g = t.Graph("g", input.GetProperty("graph"));
        FindPaths(g, t, input.GetProperty("source").GetInt32(), input.GetProperty("target").GetInt32(), input.GetProperty("k").GetInt32());
    }
}
