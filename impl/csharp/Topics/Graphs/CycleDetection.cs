// Cycle detection in a directed graph: depth-first search that watches its own path.
using System.Text.Json;
using Algoviz;

namespace Topics.Graphs;

public static class CycleDetection
{
    private enum State { Unseen, OnPath, Finished }

    /// <summary>Return the nodes of one cycle, in the order the edges run, or an empty array if there is none.</summary>
    public static int[] FindCycle(TracedGraph g, Tracer t)
    {
        State[] state = new State[g.Size];
        int[] parent = Enumerable.Repeat(-1, g.Size).ToArray();
        TracedList cycle = t.List("cycle", of: "g");

        for (int start = 0; start < g.Size; start++)
        {
            if (state[start] == State.Unseen && Visit(g, t, start, state, parent, cycle))
            {
                break;
            }
        }
        if (cycle.IsEmpty)
        {
            t.Note("Every node finished without an edge back to the current path: no cycle");
        }
        return cycle.ToArray();
    }

    /// <summary>Explore everything reachable from u. Return true as soon as a cycle has been found.</summary>
    private static bool Visit(TracedGraph g, Tracer t, int u, State[] state, int[] parent, TracedList cycle)
    {
        t.Enter("visit", [("node", g.Label(u))]);
        state[u] = State.OnPath;
        g.MarkNode(u, "active");
        bool found = false;
        foreach (int v in g.Neighbors(u))
        {
            if (state[v] == State.OnPath)
            {
                RecordCycle(g, u, v, parent, cycle); // v leads to u, and u -> v closes the loop
                found = true;
            }
            else if (state[v] == State.Unseen)
            {
                parent[v] = u;
                g.MarkEdge(u, v, "tree");
                found = Visit(g, t, v, state, parent, cycle);
            }
            else
            {
                g.MarkEdge(u, v, "rejected"); // v is finished: nothing beyond it leads back here
            }
            if (found)
            {
                break;
            }
        }
        if (!found)
        {
            state[u] = State.Finished;
            g.MarkNode(u, "visited");
        }
        t.Exit();
        return found;
    }

    /// <summary>The cycle is the path from v down to u, followed by the edge u -> v.</summary>
    private static void RecordCycle(TracedGraph g, int u, int v, int[] parent, TracedList cycle)
    {
        List<int> nodes = [u];
        while (nodes[^1] != v)
        {
            nodes.Add(parent[nodes[^1]]);
        }
        nodes.Reverse();
        for (int k = 0; k < nodes.Count; k++)
        {
            cycle.Append(nodes[k]);
            g.MarkNode(nodes[k], "path");
            g.MarkEdge(nodes[k], nodes[(k + 1) % nodes.Count], "path");
        }
    }

    public static void Run(JsonElement input, Tracer t) => FindCycle(t.Graph("g", input.GetProperty("graph")), t);
}
