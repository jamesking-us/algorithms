// Dial's algorithm: Dijkstra for small whole-number weights, with a ring of buckets in place of the priority queue.
using System.Text.Json;
using Algoviz;

namespace Topics.Graphs;

public static class DialsAlgorithm
{
    private const int Unreached = int.MaxValue;

    /// <summary>The position of node in a bucket.</summary>
    private static int Find(TracedBuckets buckets, int bucket, int node)
    {
        int i = 0;
        while (buckets.PeekKey(bucket, i) != node)
        {
            i++;
        }
        return i;
    }

    /// <summary>
    /// Return the cost of the cheapest route from source to each node (int.MaxValue if none).
    /// Every weight must be a whole number from 0 to the largest weight C. A node waits in the bucket for
    /// its distance modulo C + 1: the distances waiting at any moment span at most C + 1 values, so each
    /// bucket only ever holds nodes at one distance.
    /// </summary>
    public static int[] Dial(TracedGraph g, Tracer t, int source)
    {
        int largest = 0;
        foreach (var (_, _, w) in g.Edges)
        {
            largest = Math.Max(largest, (int)w);
        }
        TracedBuckets buckets = t.Buckets("buckets", largest + 1);
        t.Note($"The largest weight is {largest}, so {largest + 1} buckets: a node at distance d waits in bucket d mod {largest + 1}");
        int[] dist = Enumerable.Repeat(Unreached, g.Size).ToArray();
        int[] parent = Enumerable.Repeat(-1, g.Size).ToArray();

        dist[source] = 0;
        g.SetValue(source, 0);
        g.MarkNode(source, "frontier");
        buckets.Put(0, source, 0, label: g.Label(source));
        int waiting = 1;
        int d = 0; // the distance whose bucket is being emptied
        while (waiting > 0)
        {
            int b = d % (largest + 1);
            t.Set("distance", d);
            buckets.Probe(b);
            while (buckets.Size(b) > 0)
            {
                int u = buckets.PeekKey(b, 0);
                buckets.Remove(b, 0);
                waiting -= 1;
                g.MarkNode(u, "active");
                foreach (int v in g.Neighbors(u))
                {
                    int candidate = d + (int)g.Weight(u, v);
                    if (candidate < dist[v])
                    {
                        if (dist[v] != Unreached) // v is waiting already: it moves to an earlier bucket
                        {
                            g.MarkEdge(parent[v], v, "idle");
                            int old = dist[v] % (largest + 1);
                            buckets.Remove(old, Find(buckets, old, v));
                            waiting -= 1;
                        }
                        dist[v] = candidate;
                        parent[v] = u;
                        g.SetValue(v, candidate);
                        g.MarkEdge(u, v, "tree");
                        g.MarkNode(v, "frontier");
                        buckets.Put(candidate % (largest + 1), v, candidate, label: g.Label(v));
                        waiting += 1;
                    }
                }
                g.MarkNode(u, "done");
            }
            d += 1;
        }
        return dist;
    }

    public static void Run(JsonElement input, Tracer t) =>
        Dial(t.Graph("g", input.GetProperty("graph")), t, input.GetProperty("source").GetInt32());
}
