// Prim's algorithm: grow a minimum spanning tree outwards from one node.
using System.Text.Json;
using Algoviz;

namespace Topics.Graphs;

public static class Prim
{
    /// <summary>
    /// Return each node's parent in a minimum spanning tree of start's component.
    /// The tree's edges are (parent[v], v). The start node and unreachable nodes have parent -1.
    /// </summary>
    public static int[] SpanningTree(TracedGraph g, Tracer t, int start)
    {
        // cost[v] is the cheapest known edge joining v to the tree.
        double[] cost = Enumerable.Repeat(double.PositiveInfinity, g.Size).ToArray();
        int[] parent = Enumerable.Repeat(-1, g.Size).ToArray();
        bool[] inTree = new bool[g.Size];
        TracedPriorityQueue frontier = t.PriorityQueue("frontier", of: "g");
        double total = 0;

        cost[start] = 0;
        g.SetValue(start, 0);
        g.MarkNode(start, "frontier");
        frontier.Push(start, 0);

        while (!frontier.IsEmpty)
        {
            int u = frontier.Pop();
            if (inTree[u])
            {
                continue; // a stale entry: u joined the tree earlier by a cheaper edge
            }
            inTree[u] = true;
            g.MarkNode(u, "active");
            if (parent[u] != -1)
            {
                g.MarkEdge(parent[u], u, "tree");
                total += cost[u];
                t.Set("total weight", total);
            }
            foreach (int v in g.Neighbors(u))
            {
                double weight = g.Weight(u, v);
                if (!inTree[v] && weight < cost[v])
                {
                    cost[v] = weight;
                    parent[v] = u;
                    g.SetValue(v, weight);
                    g.MarkNode(v, "frontier");
                    frontier.Push(v, weight);
                }
            }
            g.MarkNode(u, "done");
        }
        return parent;
    }

    public static void Run(JsonElement input, Tracer t) =>
        SpanningTree(t.Graph("g", input.GetProperty("graph")), t, input.GetProperty("start").GetInt32());
}
