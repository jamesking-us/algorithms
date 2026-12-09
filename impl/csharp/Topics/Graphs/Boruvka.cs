// Borůvka's algorithm: in every round, each component of the forest takes its cheapest edge to another component.
using System.Text.Json;
using Algoviz;

namespace Topics.Graphs;

public static class Boruvka
{
    /// <summary>Return the edges of a minimum spanning forest, in the order they were added, and the number of rounds.</summary>
    public static (List<(int U, int V, double Weight)> Chosen, int Rounds) SpanningForest(TracedGraph g, Tracer t)
    {
        var edges = g.Edges;
        int[] leader = Enumerable.Range(0, g.Size).ToArray(); // union-find: follow leader[] upwards to reach a component's root
        int[] size = Enumerable.Repeat(1, g.Size).ToArray();
        bool[] settled = new bool[edges.Count]; // in the forest, or known to have both ends in one component
        var chosen = new List<(int U, int V, double Weight)>();
        double total = 0;
        int components = g.Size;
        int rounds = 0;
        t.Set("components", components);

        while (components > 1)
        {
            rounds++;
            t.Set("round", rounds);
            int[] cheapest = Enumerable.Repeat(-1, g.Size).ToArray(); // for each component's root, its cheapest edge out so far
            int[] picks = new int[edges.Count]; // how many components have each edge as their cheapest
            for (int k = 0; k < edges.Count; k++)
            {
                if (settled[k])
                {
                    continue;
                }
                var (u, v, weight) = edges[k];
                g.Inspect(u, v);
                int rootU = Find(leader, u);
                int rootV = Find(leader, v);
                if (rootU == rootV)
                {
                    settled[k] = true;
                    g.MarkEdge(u, v, "rejected"); // both ends are in one component now: never useful again
                    continue;
                }
                foreach (int root in new[] { rootU, rootV })
                {
                    int best = cheapest[root];
                    // Edges come in input order, so on equal weights the earlier edge stays: every component breaks ties alike.
                    if (best == -1 || weight < edges[best].Weight)
                    {
                        if (best != -1)
                        {
                            picks[best]--;
                            if (picks[best] == 0)
                            {
                                g.MarkEdge(edges[best].U, edges[best].V, "idle");
                            }
                        }
                        cheapest[root] = k;
                        picks[k]++;
                        if (picks[k] == 1)
                        {
                            g.MarkEdge(u, v, "frontier");
                        }
                    }
                }
            }

            if (cheapest.All(best => best == -1))
            {
                t.Note($"No edge leaves any component: the graph is in {components} pieces, and each now has a spanning tree");
                break;
            }
            for (int root = 0; root < g.Size; root++)
            {
                int k = cheapest[root];
                if (k == -1)
                {
                    continue;
                }
                var (u, v, weight) = edges[k];
                int rootU = Find(leader, u);
                int rootV = Find(leader, v);
                if (rootU == rootV)
                {
                    continue; // the component at the other end picked this edge too, and it is already in
                }
                Union(leader, size, rootU, rootV);
                settled[k] = true;
                chosen.Add(edges[k]);
                g.MarkEdge(u, v, "tree");
                total += weight;
                t.Set("total weight", total);
                components--;
                t.Set("components", components);
            }
        }
        return (chosen, rounds);
    }

    /// <summary>Return the root of x's tree, pointing everything on the way straight at it.</summary>
    private static int Find(int[] leader, int x)
    {
        if (leader[x] != x)
        {
            leader[x] = Find(leader, leader[x]);
        }
        return leader[x];
    }

    /// <summary>Join the trees rooted at a and b, hanging the smaller under the larger.</summary>
    private static void Union(int[] leader, int[] size, int a, int b)
    {
        if (size[a] < size[b])
        {
            (a, b) = (b, a);
        }
        leader[b] = a;
        size[a] += size[b];
    }

    public static void Run(JsonElement input, Tracer t) => SpanningForest(t.Graph("g", input.GetProperty("graph")), t);
}
