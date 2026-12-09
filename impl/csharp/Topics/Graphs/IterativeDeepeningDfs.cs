// Iterative deepening depth-first search: depth-limited searches with limits 0, 1, 2, ... until one finds the target.
using System.Text.Json;
using Algoviz;

namespace Topics.Graphs;

public static class IterativeDeepeningDfs
{
    /// <summary>Depth-limited searches from one source. Each remembers only the path it is on.</summary>
    private sealed class Deepening
    {
        private readonly TracedGraph _g;
        private readonly Tracer _t;
        private readonly int _target;
        private readonly List<int>[] _beyond; // untraced: is there anything past a node?
        private readonly bool[] _onPath;
        private readonly int[] _visits; // how often each node has been visited, over all rounds
        private readonly List<int> _touched = []; // the nodes marked in this round

        public int Total;
        public readonly List<int> Path = []; // filled in backwards once the target is found
        public bool CutOff;

        public Deepening(TracedGraph g, Tracer t, int target)
        {
            _g = g;
            _t = t;
            _target = target;
            _beyond = new List<int>[g.Size];
            for (int u = 0; u < g.Size; u++)
            {
                _beyond[u] = [];
            }
            foreach (var (u, v, _) in g.Edges)
            {
                _beyond[u].Add(v);
                if (!g.Directed)
                {
                    _beyond[v].Add(u);
                }
            }
            _onPath = new bool[g.Size];
            _visits = new int[g.Size];
        }

        /// <summary>
        /// Depth-first search from u that goes at most <paramref name="budget"/> more edges and never revisits its own path.
        /// Returns whether it reached the target. Sets CutOff if it stopped at a node with more beyond it.
        /// </summary>
        public bool Search(int u, int budget)
        {
            _t.Enter("search", [("node", _g.Label(u)), ("budget", budget)]);
            _visits[u]++;
            Total++;
            _g.SetValue(u, _visits[u]);
            if (u == _target)
            {
                Path.Add(u);
                _t.Exit();
                return true;
            }
            _touched.Add(u);
            if (budget == 0)
            {
                if (_beyond[u].Any(v => !_onPath[v]))
                {
                    CutOff = true; // the limit stopped us here: a deeper round may find more
                    _g.MarkNode(u, "frontier");
                }
                else
                {
                    _g.MarkNode(u, "visited");
                }
                _t.Exit();
                return false;
            }

            _g.MarkNode(u, "active");
            _onPath[u] = true;
            foreach (int v in _g.Neighbors(u))
            {
                if (!_onPath[v])
                {
                    _g.MarkEdge(u, v, "tree");
                    if (Search(v, budget - 1))
                    {
                        Path.Add(u);
                        _t.Exit();
                        return true;
                    }
                    _g.MarkEdge(u, v, "idle");
                }
            }
            _onPath[u] = false;
            _g.MarkNode(u, "visited");
            _t.Exit();
            return false;
        }

        /// <summary>Forget this round's marks before the next round starts again from the source.</summary>
        public void Clear()
        {
            foreach (int u in _touched)
            {
                _g.MarkNode(u, "idle");
            }
            _touched.Clear();
        }
    }

    /// <summary>Return a fewest-edges path from source to target (empty if there is none) and the number of nodes visited.</summary>
    public static (List<int> Path, int Visited) Search(TracedGraph g, Tracer t, int source, int target)
    {
        var search = new Deepening(g, t, target);
        g.MarkNode(target, "target");
        int limit = 0;
        while (true)
        {
            t.Set("limit", limit);
            int before = search.Total;
            search.CutOff = false;
            bool found = search.Search(source, limit);
            t.Set("visited this round", search.Total - before);
            t.Set("visited in all", search.Total);
            if (found)
            {
                var path = Enumerable.Reverse(search.Path).ToList();
                for (int k = 0; k < path.Count; k++)
                {
                    g.MarkNode(path[k], "path");
                    if (k > 0)
                    {
                        g.MarkEdge(path[k - 1], path[k], "path");
                    }
                }
                return (path, search.Total);
            }
            if (!search.CutOff)
            {
                t.Note("Nothing was cut off by the limit, so every reachable node has been seen: there is no route");
                return ([], search.Total);
            }
            search.Clear();
            limit++;
        }
    }

    public static void Run(JsonElement input, Tracer t) =>
        Search(t.Graph("g", input.GetProperty("graph")), t, input.GetProperty("source").GetInt32(), input.GetProperty("target").GetInt32());
}
