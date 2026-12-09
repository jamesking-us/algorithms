// Beam search: breadth-first search that keeps only the few most promising states at each level.
using System.Text.Json;
using Algoviz;

namespace Topics.GameSearch;

public static class BeamSearch
{
    /// <summary>
    /// Search outwards from `start` one level at a time, keeping at each level only the `width` states
    /// that look closest to the goal by the estimate `guess`. Returns a path to the goal, or an empty list
    /// if the beam runs dry: the states that would have led there were dropped on the way.
    /// </summary>
    public static List<int> Search(TracedGraph graph, int[] guess, int start, int goal, int width, Tracer t)
    {
        TracedQueue beam = t.Queue("beam", of: "map");
        TracedPriorityQueue candidates = t.PriorityQueue("candidates", of: "map");
        var seen = new bool[graph.Size];
        var parent = Enumerable.Repeat(-1, graph.Size).ToArray();
        seen[start] = true;
        beam.Push(start);
        graph.MarkNode(start, "active");
        int level = 0;
        if (start == goal)
        {
            return GoalPath(graph, parent, start, goal, level, t);
        }
        while (!beam.IsEmpty)
        {
            level++;
            t.Set("level", level);
            // Every state in the beam proposes the states one step on that have not been seen before.
            while (!beam.IsEmpty)
            {
                int u = beam.Pop();
                graph.MarkNode(u, "visited");
                foreach (int v in graph.Neighbors(u))
                {
                    if (!seen[v])
                    {
                        seen[v] = true;
                        parent[v] = u;
                        candidates.Push(v, guess[v]);
                        graph.MarkNode(v, "frontier");
                    }
                }
            }
            // Only the best `width` of them go on; the rest are dropped for good.
            int kept = 0;
            while (!candidates.IsEmpty)
            {
                int v = candidates.Pop();
                if (kept < width)
                {
                    kept++;
                    beam.Push(v);
                    graph.MarkNode(v, "active");
                    graph.MarkEdge(parent[v], v, "tree");
                    if (v == goal)
                    {
                        return GoalPath(graph, parent, start, goal, level, t);
                    }
                }
                else
                {
                    graph.MarkNode(v, "rejected");
                }
            }
        }
        t.Note($"The beam is empty after {level} levels: every way to the goal went through a state that was dropped");
        return [];
    }

    /// <summary>Follow the parents back from the goal and mark the path found.</summary>
    private static List<int> GoalPath(TracedGraph graph, int[] parent, int start, int goal, int level, Tracer t)
    {
        var path = new List<int> { goal };
        while (path[^1] != start)
        {
            path.Add(parent[path[^1]]);
        }
        path.Reverse();
        for (int k = 0; k < path.Count; k++)
        {
            graph.MarkNode(path[k], "path");
            if (k > 0)
            {
                graph.MarkEdge(path[k - 1], path[k], "path");
            }
        }
        t.Note($"The goal entered the beam at level {level}: a path of {path.Count - 1} steps");
        return path;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        TracedGraph graph = t.Graph("map", input.GetProperty("map"));
        int[] guess = input.GetProperty("guess").EnumerateArray().Select(g => g.GetInt32()).ToArray();
        for (int node = 0; node < graph.Size; node++)
        {
            graph.SetValue(node, guess[node]);
        }
        int goal = input.GetProperty("goal").GetInt32();
        graph.MarkNode(goal, "target");
        Search(graph, guess, input.GetProperty("start").GetInt32(), goal, input.GetProperty("width").GetInt32(), t);
    }
}
