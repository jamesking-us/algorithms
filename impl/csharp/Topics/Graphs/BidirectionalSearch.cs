// Bidirectional search: breadth-first search from both ends at once, until the two meet.
using System.Text.Json;
using Algoviz;

namespace Topics.Graphs;

public static class BidirectionalSearch
{
    /// <summary>One of the two searches: its queue, what it has reached, and how it got there.</summary>
    private sealed class Side
    {
        public readonly TracedQueue Queue;
        public readonly int[] Parent;
        public readonly int[] Dist; // -1: not reached by this search
        public readonly string Finished; // the state its processed nodes are shown in
        public int Processed; // how many nodes it has taken out of its queue

        public Side(TracedGraph g, Tracer t, string name, int start, string finished)
        {
            Queue = t.Queue(name, of: "g");
            Parent = Enumerable.Repeat(-1, g.Size).ToArray();
            Dist = Enumerable.Repeat(-1, g.Size).ToArray();
            Finished = finished;
            Dist[start] = 0;
            g.SetValue(start, 0);
            g.MarkNode(start, "frontier");
            Queue.Push(start);
        }
    }

    /// <summary>
    /// Process every node now in the queue: one whole layer.
    /// Returns the edge (u, v) on which this search first touches a node of the other one.
    /// </summary>
    private static (int U, int V)? ExpandLayer(TracedGraph g, Side side, Side other)
    {
        for (int count = side.Queue.Count; count > 0; count--)
        {
            int u = side.Queue.Pop();
            side.Processed++;
            g.MarkNode(u, "active");
            foreach (int v in g.Neighbors(u))
            {
                if (other.Dist[v] != -1)
                {
                    return (u, v); // v belongs to the other search: the two have met
                }
                if (side.Dist[v] == -1)
                {
                    side.Dist[v] = side.Dist[u] + 1;
                    side.Parent[v] = u;
                    g.SetValue(v, side.Dist[v]);
                    g.MarkEdge(u, v, "tree");
                    g.MarkNode(v, "frontier");
                    side.Queue.Push(v);
                }
            }
            g.MarkNode(u, side.Finished);
        }
        return null;
    }

    /// <summary>The nodes from `node` back to where this search started.</summary>
    private static List<int> WalkBack(Side side, int node)
    {
        var nodes = new List<int> { node };
        while (side.Parent[nodes[^1]] != -1)
        {
            nodes.Add(side.Parent[nodes[^1]]);
        }
        return nodes;
    }

    /// <summary>Return the nodes of a shortest path from source to target, or an empty list if there is none.</summary>
    public static List<int> FindPath(TracedGraph g, Tracer t, int source, int target)
    {
        if (source == target)
        {
            g.MarkNode(source, "path");
            return [source];
        }
        var forward = new Side(g, t, "forward", source, "visited");
        var backward = new Side(g, t, "backward", target, "done");

        (int U, int V)? meeting = null;
        Side turn = forward, waiting = backward;
        while (meeting is null && !turn.Queue.IsEmpty && !waiting.Queue.IsEmpty)
        {
            meeting = ExpandLayer(g, turn, waiting);
            t.Set("nodes processed", forward.Processed + backward.Processed);
            (turn, waiting) = (waiting, turn);
        }
        if (meeting is null)
        {
            t.Note("One search has nothing left to explore, so no path joins the two ends");
            return [];
        }

        // The meeting edge has one end in each search: a was reached from the source, b from the target.
        var (a, b) = forward.Dist[meeting.Value.U] != -1 ? meeting.Value : (meeting.Value.V, meeting.Value.U);
        List<int> path = WalkBack(forward, a);
        path.Reverse();
        path.AddRange(WalkBack(backward, b));
        t.Note($"The searches meet on edge {g.Label(a)} – {g.Label(b)}: "
            + $"{forward.Dist[a]} + 1 + {backward.Dist[b]} = {path.Count - 1} edges");
        for (int k = 0; k < path.Count; k++)
        {
            g.MarkNode(path[k], "path");
            if (k + 1 < path.Count)
            {
                g.MarkEdge(path[k], path[k + 1], "path");
            }
        }
        return path;
    }

    /// <summary>
    /// How many nodes ordinary breadth-first search from the source takes out of its queue
    /// before it reaches the target, or before it gives up. Runs untraced, for comparison.
    /// </summary>
    public static int NodesProcessedByPlainSearch(TracedGraph g, int source, int target)
    {
        var adjacent = new List<int>[g.Size];
        for (int u = 0; u < g.Size; u++)
        {
            adjacent[u] = [];
        }
        foreach (var (u, v, _) in g.Edges)
        {
            adjacent[u].Add(v);
            adjacent[v].Add(u);
        }
        bool[] seen = new bool[g.Size];
        seen[source] = true;
        var queue = new List<int> { source };
        int processed = 0;
        while (processed < queue.Count && !seen[target])
        {
            int u = queue[processed];
            processed++;
            foreach (int v in adjacent[u])
            {
                if (!seen[v])
                {
                    seen[v] = true;
                    queue.Add(v);
                }
            }
        }
        return processed;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        TracedGraph g = t.Graph("g", input.GetProperty("graph"));
        int source = input.GetProperty("source").GetInt32();
        int target = input.GetProperty("target").GetInt32();
        FindPath(g, t, source, target);
        int plain = NodesProcessedByPlainSearch(g, source, target);
        t.Note($"Breadth-first search from {g.Label(source)} alone would have processed {plain} nodes to learn the same");
    }
}
