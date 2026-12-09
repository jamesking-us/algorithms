// Critical path method: earliest and latest start of every task in a project, and the chain of tasks that cannot slip.
using System.Text.Json;
using Algoviz;

namespace Topics.Graphs;

public static class CriticalPathMethod
{
    // The rows of the table.
    private const int Duration = 0, EarlyStart = 1, EarlyFinish = 2, LateStart = 3, LateFinish = 4, Slack = 5;

    /// <summary>Kahn's algorithm, untraced except for the order it produces.</summary>
    private static int[] TopologicalOrder(TracedGraph g, Tracer t)
    {
        int[] indegree = new int[g.Size];
        var successors = new List<int>[g.Size];
        for (int u = 0; u < g.Size; u++)
        {
            successors[u] = [];
        }
        foreach (var (u, v, _) in g.Edges)
        {
            indegree[v] += 1;
            successors[u].Add(v);
        }
        TracedList order = t.List("order", of: "g");
        var ready = new Queue<int>();
        for (int u = 0; u < g.Size; u++)
        {
            if (indegree[u] == 0)
            {
                ready.Enqueue(u);
            }
        }
        while (ready.Count > 0)
        {
            int u = ready.Dequeue();
            order.Append(u);
            foreach (int v in successors[u])
            {
                indegree[v] -= 1;
                if (indegree[v] == 0)
                {
                    ready.Enqueue(v);
                }
            }
        }
        return order.ToArray();
    }

    /// <summary>
    /// Return the length of the project and the slack of every task.
    /// Node u is a task that takes duration[u]; an edge u -> v says that v cannot start before u finishes.
    /// The graph must have no cycle.
    /// </summary>
    public static (int Length, int[] Slack) CriticalPath(TracedGraph g, TracedGrid schedule, Tracer t, int[] duration)
    {
        int n = g.Size;
        for (int u = 0; u < n; u++)
        {
            schedule.Set(Duration, u, duration[u]);
            g.SetValue(u, 0);
        }
        int[] order = TopologicalOrder(g, t);

        // Forward pass: a task can start once the last of the tasks before it has finished.
        int[] earlyStart = new int[n];
        int[] earlyFinish = new int[n];
        foreach (int u in order)
        {
            g.MarkNode(u, "active");
            schedule.Set(EarlyStart, u, earlyStart[u]);
            earlyFinish[u] = earlyStart[u] + duration[u];
            schedule.Set(EarlyFinish, u, earlyFinish[u]);
            foreach (int v in g.Neighbors(u))
            {
                if (earlyFinish[u] > earlyStart[v])
                {
                    earlyStart[v] = earlyFinish[u];
                    g.SetValue(v, earlyStart[v]);
                }
            }
            g.MarkNode(u, "visited");
        }
        int length = 0;
        for (int u = 0; u < n; u++)
        {
            length = Math.Max(length, earlyFinish[u]);
        }
        t.Set("project length", length);

        // Backward pass: a task must finish before the first of the tasks after it has to start.
        t.Note("Backward pass, from the end: the latest each task may finish without delaying the project");
        for (int u = 0; u < n; u++)
        {
            g.SetValue(u, null);
        }
        int[] lateStart = new int[n];
        int[] lateFinish = Enumerable.Repeat(length, n).ToArray();
        int[] slack = new int[n];
        for (int k = order.Length - 1; k >= 0; k--)
        {
            int u = order[k];
            g.MarkNode(u, "active");
            foreach (int v in g.Neighbors(u))
            {
                if (lateStart[v] < lateFinish[u])
                {
                    lateFinish[u] = lateStart[v];
                }
            }
            schedule.Set(LateFinish, u, lateFinish[u]);
            lateStart[u] = lateFinish[u] - duration[u];
            schedule.Set(LateStart, u, lateStart[u]);
            slack[u] = lateStart[u] - earlyStart[u];
            schedule.Set(Slack, u, slack[u]);
            g.SetValue(u, slack[u]);
            g.MarkNode(u, slack[u] == 0 ? "path" : "done");
        }

        // A dependency is critical when it joins two critical tasks with no gap between them.
        foreach (var (u, v, _) in g.Edges)
        {
            if (slack[u] == 0 && slack[v] == 0 && earlyFinish[u] == earlyStart[v])
            {
                g.MarkEdge(u, v, "path");
            }
        }
        return (length, slack);
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("path", "Critical");
        t.Legend("done", "Has slack");
        TracedGraph g = t.Graph("g", input.GetProperty("graph"));
        var labels = Enumerable.Range(0, g.Size).Select(g.Label).ToList();
        TracedGrid schedule = t.Table(
            "schedule", ["duration", "earliest start", "earliest finish", "latest start", "latest finish", "slack"], labels);
        int[] durations = input.GetProperty("durations").EnumerateArray().Select(d => d.GetInt32()).ToArray();
        CriticalPath(g, schedule, t, durations);
    }
}
