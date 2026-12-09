// Girvan-Newman: find communities by removing, again and again, the edge that the most shortest paths cross.
using System.Text.Json;
using Algoviz;

namespace Topics.Graphs;

public static class GirvanNewman
{
    /// <summary>
    /// For every edge still present, the number of shortest paths between pairs of nodes that cross it.
    /// A pair joined by several shortest paths shares its one unit equally among them. This is Brandes'
    /// method: one breadth-first search per source, then a pass back from the farthest nodes.
    /// </summary>
    public static double[] EdgeBetweenness(int n, List<(int U, int V)> ends, bool[] present)
    {
        var adjacent = new List<(int W, int K)>[n]; // (neighbour, edge number)
        for (int v = 0; v < n; v++)
        {
            adjacent[v] = [];
        }
        for (int k = 0; k < ends.Count; k++)
        {
            if (present[k])
            {
                adjacent[ends[k].U].Add((ends[k].V, k));
                adjacent[ends[k].V].Add((ends[k].U, k));
            }
        }
        double[] score = new double[ends.Count];
        for (int s = 0; s < n; s++)
        {
            int[] distance = Enumerable.Repeat(-1, n).ToArray();
            long[] paths = new long[n];
            var before = new List<(int V, int K)>[n];
            for (int v = 0; v < n; v++)
            {
                before[v] = [];
            }
            var order = new List<int>();
            distance[s] = 0;
            paths[s] = 1;
            var queue = new List<int> { s };
            for (int head = 0; head < queue.Count; head++)
            {
                int v = queue[head];
                order.Add(v);
                foreach (var (w, k) in adjacent[v])
                {
                    if (distance[w] < 0)
                    {
                        distance[w] = distance[v] + 1;
                        queue.Add(w);
                    }
                    if (distance[w] == distance[v] + 1)
                    {
                        paths[w] += paths[v];
                        before[w].Add((v, k));
                    }
                }
            }
            double[] dependency = new double[n];
            for (int i = order.Count - 1; i >= 0; i--)
            {
                int w = order[i];
                foreach (var (v, k) in before[w])
                {
                    double share = (double)paths[v] / paths[w] * (1.0 + dependency[w]);
                    score[k] += share;
                    dependency[v] += share;
                }
            }
        }
        for (int k = 0; k < ends.Count; k++)
        {
            score[k] /= 2; // every pair was counted from both ends
        }
        return score;
    }

    /// <summary>Number the connected components 0, 1, 2, ... in order of their smallest node.</summary>
    public static int[] Communities(int n, List<(int U, int V)> ends, bool[] present)
    {
        var adjacent = new List<int>[n];
        for (int v = 0; v < n; v++)
        {
            adjacent[v] = [];
        }
        for (int k = 0; k < ends.Count; k++)
        {
            if (present[k])
            {
                adjacent[ends[k].U].Add(ends[k].V);
                adjacent[ends[k].V].Add(ends[k].U);
            }
        }
        int[] group = Enumerable.Repeat(-1, n).ToArray();
        int count = 0;
        for (int s = 0; s < n; s++)
        {
            if (group[s] != -1)
            {
                continue;
            }
            group[s] = count;
            var queue = new List<int> { s };
            for (int head = 0; head < queue.Count; head++)
            {
                foreach (int w in adjacent[queue[head]])
                {
                    if (group[w] == -1)
                    {
                        group[w] = count;
                        queue.Add(w);
                    }
                }
            }
            count += 1;
        }
        return group;
    }

    /// <summary>
    /// How much more the communities hold of the original edges than random wiring with the same degrees would.
    /// Q = sum over communities c of L_c / m - (d_c / 2m)^2, where L_c counts the edges inside c and d_c adds up
    /// the degrees of its nodes. Worked in whole numbers as (4m sum L_c - sum d_c^2) / 4m^2.
    /// </summary>
    public static double Modularity(int n, List<(int U, int V)> ends, int[] group)
    {
        long m = ends.Count;
        if (m == 0)
        {
            return 0.0;
        }
        long[] inside = new long[n];
        long[] degree = new long[n];
        foreach (var (u, v) in ends)
        {
            degree[group[u]] += 1;
            degree[group[v]] += 1;
            if (group[u] == group[v])
            {
                inside[group[u]] += 1;
            }
        }
        long numerator = 0;
        for (int c = 0; c < n; c++)
        {
            numerator += 4 * m * inside[c] - degree[c] * degree[c];
        }
        return (double)numerator / (4 * m * m);
    }

    /// <summary>Write each node's community number beside it, where it changed.</summary>
    private static void Show(TracedGraph g, Tracer t, int[] shown, int[] group)
    {
        for (int x = 0; x < g.Size; x++)
        {
            if (shown[x] != group[x])
            {
                shown[x] = group[x];
                g.SetValue(x, group[x]);
            }
        }
        t.Set("communities", group.Max() + 1);
    }

    /// <summary>Remove every edge in turn and return the split into communities with the highest modularity, and that modularity.</summary>
    public static (int[] Group, double Best) FindCommunities(TracedGraph g, TracedPlot chart, Tracer t)
    {
        int n = g.Size;
        var ends = g.Edges.Select(e => (e.U, e.V)).ToList();
        int m = ends.Count;
        bool[] present = Enumerable.Repeat(true, m).ToArray();
        int[] shown = Enumerable.Repeat(-1, n).ToArray();
        int[] group = Communities(n, ends, present);
        Show(g, t, shown, group);
        double q = Modularity(n, ends, group);
        t.Set("modularity", q);
        chart.Add("modularity", 0, q);
        double best = q;
        int[] bestGroup = group;

        for (int step = 1; step <= m; step++)
        {
            double[] score = EdgeBetweenness(n, ends, present);
            int cut = -1;
            for (int k = 0; k < m; k++)
            {
                if (present[k])
                {
                    var (a, b) = ends[k];
                    if (score[k] != g.Weight(a, b))
                    {
                        g.SetWeight(a, b, score[k]);
                    }
                    if (cut == -1 || score[k] > score[cut] + 1e-9)
                    {
                        cut = k; // the first edge with the highest score
                    }
                }
            }
            var (u, v) = ends[cut];
            g.MarkEdge(u, v, "active");
            present[cut] = false;
            g.MarkEdge(u, v, "rejected");

            int[] split = Communities(n, ends, present);
            if (!split.SequenceEqual(group))
            {
                group = split;
                Show(g, t, shown, group);
                q = Modularity(n, ends, group);
                t.Set("modularity", q);
                if (q > best + 1e-9)
                {
                    best = q;
                    bestGroup = group;
                }
            }
            chart.Add("modularity", step, q);
        }

        t.Note("The split with the highest modularity is the answer");
        Show(g, t, shown, bestGroup);
        t.Set("modularity", best);
        foreach (var (u, v) in ends)
        {
            g.MarkEdge(u, v, bestGroup[u] == bestGroup[v] ? "done" : "rejected");
        }
        return (bestGroup, best);
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("active", "Most crossed");
        t.Legend("rejected", "Removed");
        t.Legend("done", "Inside a community");
        TracedGraph g = t.Graph("g", input.GetProperty("graph"));
        TracedPlot chart = t.Plot("modularity", ["modularity"], "edges removed", "modularity");
        FindCommunities(g, chart, t);
    }
}
