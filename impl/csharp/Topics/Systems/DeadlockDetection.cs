// Deadlock detection: when every resource has a single instance, the processes are deadlocked
// exactly when the wait-for graph has a cycle. Build that graph from the resource-allocation graph,
// then search it depth first for a cycle.
using System.Text.Json;
using Algoviz;

namespace Topics.Systems;

public static class DeadlockDetection
{
    private enum State { Unseen, OnPath, Finished }

    /// <summary>In the resource-allocation graph an edge P -> R is a request and R -> Q an assignment.
    /// P waits for Q when it requests a resource that Q holds. Return the wait-for edges and, for
    /// each, the resource it goes through.</summary>
    private static (List<(int P, int Q)> Edges, List<int> Via) WaitForEdges(TracedGraph rag, int processes)
    {
        var edges = new List<(int P, int Q)>();
        var via = new List<int>();
        for (int p = 0; p < processes; p++)
        {
            foreach (int r in rag.Neighbors(p)) // p requests r
            {
                foreach (int q in rag.Neighbors(r)) // r is held by q
                {
                    if (!edges.Contains((p, q)))
                    {
                        edges.Add((p, q));
                        via.Add(r);
                    }
                }
            }
        }
        return (edges, via);
    }

    /// <summary>Return the processes on one cycle of the wait-for graph, in the order they wait for
    /// one another, or an empty array if there is no cycle.</summary>
    private static int[] FindDeadlock(TracedGraph g, Tracer t)
    {
        State[] state = new State[g.Size];
        int[] parent = Enumerable.Repeat(-1, g.Size).ToArray();
        TracedList cycle = t.List("deadlocked", of: "wait-for");
        for (int start = 0; start < g.Size; start++)
        {
            if (state[start] == State.Unseen && Visit(g, t, start, state, parent, cycle))
            {
                break;
            }
        }
        return cycle.ToArray();
    }

    /// <summary>Follow everything u waits for. Return true as soon as a cycle has been found.</summary>
    private static bool Visit(TracedGraph g, Tracer t, int u, State[] state, int[] parent, TracedList cycle)
    {
        t.Enter("visit", [("process", g.Label(u))]);
        state[u] = State.OnPath;
        g.MarkNode(u, "active");
        bool found = false;
        foreach (int v in g.Neighbors(u))
        {
            if (state[v] == State.OnPath)
            {
                RecordCycle(g, u, v, parent, cycle); // v waits, through the path, for u, and u waits for v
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
                g.MarkEdge(u, v, "rejected"); // v is finished: nothing it waits for leads back here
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

    /// <summary>Detect a deadlock among the first <paramref name="processes"/> nodes of the
    /// resource-allocation graph.</summary>
    public static int[] Detect(JsonElement graph, int processes, Tracer t)
    {
        TracedGraph rag = t.Graph("resources", graph);
        var (edges, via) = WaitForEdges(rag, processes);
        var nodes = graph.GetProperty("nodes").EnumerateArray().Take(processes).ToList();
        var spec = JsonSerializer.SerializeToElement(new
        {
            directed = true,
            nodes,
            edges = edges.Select(edge => new[] { edge.P, edge.Q }).ToList(),
        });
        TracedGraph waitFor = t.Graph("wait-for", spec);
        int[] cycle = FindDeadlock(waitFor, t);
        if (cycle.Length == 0)
        {
            t.Note("Every process finished without waiting, through others, for itself: no deadlock");
            return cycle;
        }
        string names = string.Join(", ", cycle.Select(waitFor.Label));
        t.Note($"{names} wait for one another in a circle: they are deadlocked");
        for (int k = 0; k < cycle.Length; k++)
        {
            int p = cycle[k];
            int q = cycle[(k + 1) % cycle.Length];
            int r = via[edges.IndexOf((p, q))];
            rag.MarkNode(p, "path");
            rag.MarkNode(r, "path");
            rag.MarkEdge(p, r, "path");
            rag.MarkEdge(r, q, "path");
        }
        return cycle;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("path", "Deadlocked");
        Detect(input.GetProperty("graph"), input.GetProperty("processes").GetInt32(), t);
    }
}
