// Brandes' algorithm: how often each node lies on the shortest paths between two others, from one breadth-first search per node.
using System.Text.Json;
using Algoviz;

namespace Topics.Graphs;

public static class BetweennessCentrality
{
    private const int Distance = 0, Paths = 1, Dependency = 2; // the rows of the table

    /// <summary>
    /// Return the betweenness centrality of every node of an unweighted, undirected graph.
    /// The search from each source is shown step by step for the first `shown` sources; for the others only the
    /// totals are.
    /// </summary>
    public static double[] Betweenness(TracedGraph g, TracedGrid counts, Tracer t, int shown)
    {
        int n = g.Size;
        double[] centrality = new double[n];
        for (int v = 0; v < n; v++)
        {
            g.SetValue(v, 0);
        }
        TracedQueue queue = t.Queue("queue", of: "g");
        TracedStack order = t.Stack("order", of: "g");
        for (int s = 0; s < n; s++)
        {
            if (s == shown)
            {
                t.Note("The other sources work the same way. From here on only the totals are shown");
                for (int v = 0; v < n; v++)
                {
                    foreach (int row in new[] { Distance, Paths, Dependency })
                    {
                        counts.Clear(row, v);
                    }
                }
            }
            t.Set("source", g.Label(s));
            if (s >= shown)
            {
                t.Pause();
            }
            double[] dependency = SingleSource(g, counts, queue, order, s);
            if (s >= shown)
            {
                t.Resume();
            }
            for (int v = 0; v < n; v++)
            {
                if (v != s && dependency[v] > 0)
                {
                    centrality[v] += dependency[v];
                    g.SetValue(v, centrality[v]);
                }
            }
        }
        // Each pair u, v was counted twice: once from u and once from v.
        for (int v = 0; v < n; v++)
        {
            centrality[v] /= 2;
            g.SetValue(v, centrality[v]);
        }
        t.Note("Every pair was counted from both ends, so each total is halved");
        double highest = 0.0;
        for (int v = 0; v < n; v++)
        {
            highest = Math.Max(highest, centrality[v]);
        }
        for (int v = 0; v < n; v++)
        {
            if (highest > 0 && centrality[v] == highest)
            {
                g.MarkNode(v, "target");
            }
        }
        return centrality;
    }

    /// <summary>Breadth-first search from s, then the dependency of s on every node, farthest nodes first.</summary>
    private static double[] SingleSource(TracedGraph g, TracedGrid counts, TracedQueue queue, TracedStack order, int s)
    {
        int n = g.Size;
        int[] distance = Enumerable.Repeat(-1, n).ToArray();
        int[] paths = new int[n]; // the number of shortest paths from s
        double[] dependency = new double[n];
        var before = new List<int>[n]; // the nodes just before each node on its shortest paths from s
        for (int v = 0; v < n; v++)
        {
            before[v] = [];
            counts.Clear(Distance, v);
            counts.Set(Paths, v, 0);
            counts.SetReal(Dependency, v, 0.0);
        }

        g.MarkNode(s, "pivot");
        distance[s] = 0;
        paths[s] = 1;
        counts.Set(Distance, s, 0);
        counts.Set(Paths, s, 1);
        queue.Push(s);
        while (!queue.IsEmpty)
        {
            int v = queue.Pop();
            order.Push(v);
            if (v != s)
            {
                g.MarkNode(v, "visited");
            }
            foreach (int w in g.Neighbors(v))
            {
                if (distance[w] < 0)
                {
                    distance[w] = distance[v] + 1;
                    counts.Set(Distance, w, distance[w]);
                    g.MarkNode(w, "frontier");
                    queue.Push(w);
                }
                if (distance[w] == distance[v] + 1)
                {
                    paths[w] += paths[v]; // every shortest path to v, extended by the edge to w
                    counts.Set(Paths, w, paths[w]);
                    before[w].Add(v);
                    g.MarkEdge(v, w, "tree");
                }
            }
        }

        // Farthest first: when w leaves the stack, everything after it on a shortest path has been counted.
        while (!order.IsEmpty)
        {
            int w = order.Pop();
            counts.SetReal(Dependency, w, dependency[w]);
            foreach (int v in before[w])
            {
                dependency[v] += (double)paths[v] / paths[w] * (1.0 + dependency[w]);
            }
            if (w != s)
            {
                g.MarkNode(w, "done");
            }
        }

        for (int v = 0; v < n; v++)
        {
            g.MarkNode(v, "idle");
            foreach (int w in before[v])
            {
                g.MarkEdge(w, v, "idle");
            }
        }
        return dependency;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("pivot", "Source");
        t.Legend("target", "Most central");
        TracedGraph g = t.Graph("g", input.GetProperty("graph"));
        var labels = Enumerable.Range(0, g.Size).Select(g.Label).ToList();
        TracedGrid counts = t.Table("counts", ["distance", "paths", "dependency"], labels);
        Betweenness(g, counts, t, input.GetProperty("shown").GetInt32());
    }
}
