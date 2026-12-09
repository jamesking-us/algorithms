// IDA*: depth-first searches that give up beyond a bound on cost so far plus estimated cost to go, raising the bound each time.
using System.Text.Json;
using Algoviz;

namespace Topics.Graphs;

public static class IdaStar
{
    /// <summary>Depth-first searches from one source, each cut off where cost so far plus estimate exceeds a bound.</summary>
    private sealed class BoundedSearch(TracedGraph g, Tracer t, TracedGrid estimate, int goal)
    {
        private readonly bool[] _onPath = new bool[g.Size];
        private readonly List<int> _touched = []; // the nodes shown in this round

        public readonly List<int> Path = []; // filled in backwards once the goal is found
        public int? NextBound; // the smallest f that went over the bound in this round
        public int Expanded;
        public int RouteCost; // what the route found costs

        /// <summary>Depth-first search from u, reached at this cost, that never revisits its own path. Returns whether it reached the goal.</summary>
        public bool Search(int u, int cost, int bound)
        {
            int h = estimate.Get(0, u); // the estimate table has one row: the estimated cost from each node to the goal
            int f = cost + h;
            g.SetValue(u, f);
            if (!_touched.Contains(u))
            {
                _touched.Add(u);
            }
            if (f > bound)
            {
                g.MarkNode(u, "rejected"); // over the bound: this round goes no further here
                if (NextBound is null || f < NextBound)
                {
                    NextBound = f;
                    t.Set("next bound", f);
                }
                return false;
            }
            if (u == goal)
            {
                Path.Add(u);
                RouteCost = cost;
                return true;
            }

            g.MarkNode(u, "active");
            _onPath[u] = true;
            Expanded++;
            foreach (int v in g.Neighbors(u))
            {
                if (!_onPath[v])
                {
                    g.MarkEdge(u, v, "tree");
                    if (Search(v, cost + (int)g.Weight(u, v), bound))
                    {
                        Path.Add(u);
                        return true;
                    }
                    g.MarkEdge(u, v, "idle");
                }
            }
            _onPath[u] = false;
            g.MarkNode(u, "visited");
            return false;
        }

        /// <summary>Wipe this round's numbers and marks before the next round starts again from the source.</summary>
        public void Clear()
        {
            foreach (int u in _touched)
            {
                g.SetValue(u, null);
                g.MarkNode(u, u == goal ? "target" : "idle");
            }
            _touched.Clear();
        }
    }

    /// <summary>
    /// Return the nodes of a cheapest path from source to goal (empty if there is none),
    /// the number of rounds, and the number of node expansions over all rounds.
    /// </summary>
    public static (List<int> Path, int Rounds, int Expanded) FindPath(TracedGraph g, Tracer t, TracedGrid estimate, int source, int goal)
    {
        var search = new BoundedSearch(g, t, estimate, goal);
        g.MarkNode(goal, "target");
        int bound = estimate.Get(0, source);
        int rounds = 0;
        while (true)
        {
            rounds++;
            t.Set("round", rounds);
            t.Set("bound", bound);
            search.NextBound = null;
            t.Set("next bound", null);
            bool found = search.Search(source, 0, bound);
            t.Set("expanded", search.Expanded);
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
                t.Set("route cost", search.RouteCost);
                return (path, rounds, search.Expanded);
            }
            if (search.NextBound is not int next)
            {
                t.Note("Nothing went over the bound, so every route has been tried: there is no route to the goal");
                return ([], rounds, search.Expanded);
            }
            search.Clear();
            bound = next;
        }
    }

    public static void Run(JsonElement input, Tracer t)
    {
        TracedGraph g = t.Graph("g", input.GetProperty("graph"));
        TracedGrid estimate = t.Grid("estimate", input.GetProperty("estimate"));
        FindPath(g, t, estimate, input.GetProperty("source").GetInt32(), input.GetProperty("goal").GetInt32());
    }
}
