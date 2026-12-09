// Eulerian path: Hierholzer's algorithm walks until it is stuck, then backs up to pick up the edges it missed.
using System.Text.Json;
using Algoviz;

namespace Topics.Graphs;

public static class EulerianPath
{
    /// <summary>Return the nodes of a walk that uses every edge exactly once, or nothing if there is no such walk.</summary>
    public static int[] EulerianTrail(TracedGraph g, Tracer t)
    {
        int n = g.Size;
        var ends = new List<(int U, int V)>();
        var touching = new List<int>[n]; // the edges at each node
        for (int u = 0; u < n; u++)
        {
            touching[u] = [];
        }
        foreach (var (u, v, _) in g.Edges)
        {
            touching[u].Add(ends.Count);
            touching[v].Add(ends.Count);
            ends.Add((u, v));
        }

        // A walk enters and leaves a node in pairs of edges, so only its two ends may have an odd number.
        int[] unused = new int[n]; // edges at each node that the walk has not used yet
        var odd = new List<int>();
        for (int u = 0; u < n; u++)
        {
            unused[u] = touching[u].Count;
            g.SetValue(u, unused[u]);
            if (unused[u] % 2 == 1)
            {
                odd.Add(u);
            }
        }
        foreach (int u in odd)
        {
            g.MarkNode(u, "target");
        }
        t.Set("odd nodes", odd.Count);
        if (odd.Count > 2)
        {
            t.Note($"{odd.Count} nodes have an odd number of edges. A walk uses up the edges of every node "
                + "it passes through two at a time, so only its two ends can be odd: no walk uses every edge once");
            return [];
        }
        int start = 0;
        if (odd.Count == 2)
        {
            t.Note($"Two nodes are odd, so the walk must start at one and end at the other. Start at {g.Label(odd[0])}");
            start = odd[0];
        }
        else
        {
            t.Note("No node is odd, so the walk can start anywhere and will end where it started");
            while (start < n - 1 && unused[start] == 0)
            {
                start++;
            }
        }

        bool[] used = new bool[ends.Count];
        int[] looked = new int[n]; // how many of each node's edges the walk has already looked at
        TracedStack stack = t.Stack("stack", of: "g");
        TracedList trail = t.List("trail", of: "g");
        stack.Push(start);
        g.MarkNode(start, "active");
        while (!stack.IsEmpty)
        {
            int u = stack.Top;
            while (looked[u] < touching[u].Count && used[touching[u][looked[u]]])
            {
                looked[u]++;
            }
            if (looked[u] < touching[u].Count)
            {
                // Walk on along an unused edge.
                int k = touching[u][looked[u]];
                int v = ends[k].U == u ? ends[k].V : ends[k].U;
                used[k] = true;
                g.MarkEdge(u, v, "tree");
                unused[u]--;
                g.SetValue(u, unused[u]);
                unused[v]--;
                g.SetValue(v, unused[v]);
                g.MarkNode(u, "frontier");
                stack.Push(v);
                g.MarkNode(v, "active");
            }
            else
            {
                // Stuck: every edge here is used, so this node's place in the trail is settled.
                stack.Pop();
                g.MarkNode(u, "done");
                if (!trail.IsEmpty)
                {
                    g.MarkEdge(trail.Get(trail.Count - 1), u, "path");
                }
                trail.Append(u);
            }
        }

        if (trail.Count != ends.Count + 1)
        {
            t.Note("The walk is over but some edges were never reached: the graph is in separate pieces, so no walk uses them all");
            return [];
        }
        return trail.ToArray();
    }

    public static void Run(JsonElement input, Tracer t) => EulerianTrail(t.Graph("g", input.GetProperty("graph")), t);
}
