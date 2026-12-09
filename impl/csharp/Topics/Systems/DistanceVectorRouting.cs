// Distance-vector routing: every router keeps its best known distance to every destination and the
// neighbour that route goes through. In each round, routers whose distances changed send their whole
// vector to their neighbours, and each router that hears something recomputes every distance as the
// cheapest link cost plus that neighbour's distance (Bellman-Ford, run by the routers themselves).
// Good news spreads quickly; after a link fails, routers can count to infinity, which is capped.
using System.Text.Json;
using Algoviz;

namespace Topics.Systems;

public static class DistanceVectorRouting
{
    /// <summary>A link change: at the start of round Round, link U-V gets the new cost.</summary>
    public sealed record Change(int Round, int U, int V, int Cost);

    /// <summary>The vector router u sends to neighbour v. With poisoned reverse, u tells v that destinations
    /// it reaches through v are unreachable, so v never routes back through u.</summary>
    private static int[] Advertisement(int[][] dist, int[][] via, int u, int v, int infinity, bool poisonedReverse)
    {
        int[] vector = (int[])dist[u].Clone();
        if (poisonedReverse)
        {
            for (int d = 0; d < vector.Length; d++)
            {
                if (d != u && via[u][d] == v)
                {
                    vector[d] = infinity;
                }
            }
        }
        return vector;
    }

    /// <summary>Show whether edge u-v carries a route to the watched destination: one way, both ways (a
    /// loop), or not at all.</summary>
    private static void MarkRoute(TracedGraph g, int[][] via, int watch, int u, int v)
    {
        bool there = via[u][watch] == v;
        bool back = via[v][watch] == u;
        g.MarkEdge(u, v, there && back ? "path" : there || back ? "tree" : "idle");
    }

    /// <summary>Run rounds until no router's vector changes and no link change is left, or maxRounds. A cost
    /// of infinity takes a link down. Return every router's final distances.</summary>
    public static int[][] DistanceVector(TracedGraph g, Tracer t, int infinity, int watch, IReadOnlyList<Change> changes,
        bool poisonedReverse, int maxRounds)
    {
        int n = g.Size;
        var labels = Enumerable.Range(0, n).Select(g.Label).ToList();
        TracedGrid table = t.Table("distances", labels, labels); // row u: router u's distance to each destination
        var neighbours = Enumerable.Range(0, n).Select(_ => new List<int>()).ToList();
        foreach (var (u, v, _) in g.Edges)
        {
            neighbours[u].Add(v);
            neighbours[v].Add(u);
        }
        int[][] dist = Enumerable.Range(0, n).Select(_ => Enumerable.Repeat(infinity, n).ToArray()).ToArray();
        int[][] via = Enumerable.Range(0, n).Select(_ => Enumerable.Repeat(-1, n).ToArray()).ToArray(); // next hop of each route
        var heard = new int[n, n][]; // heard[u, v]: v's last vector to u, or null
        for (int u = 0; u < n; u++)
        {
            dist[u][u] = 0;
            via[u][u] = u;
            table.Set(u, u, 0);
        }
        g.MarkNode(watch, "target");
        g.SetValue(watch, 0);

        var advertise = Enumerable.Range(0, n).ToList(); // at first every router sends its vector
        var marked = new List<(int R, int C)>(); // cells that changed in the last round
        int rounds = 0;
        int nextChange = 0;
        while (rounds < maxRounds)
        {
            if (advertise.Count == 0)
            {
                if (nextChange == changes.Count)
                {
                    t.Note($"No vector changed in round {rounds}: the tables have converged");
                    return dist;
                }
                t.Note($"No vector changed in round {rounds}: the tables have converged, until a link changes");
                rounds = Math.Max(rounds, changes[nextChange].Round - 1);
            }
            rounds++;
            t.Set("round", rounds);
            bool[] hears = new bool[n]; // routers that must recompute

            while (nextChange < changes.Count && changes[nextChange].Round <= rounds)
            {
                var (_, u, v, cost) = changes[nextChange];
                nextChange++;
                g.SetWeight(u, v, cost);
                if (cost >= infinity)
                {
                    g.LabelEdge(u, v, "down");
                    t.Note($"The link {labels[u]}-{labels[v]} goes down");
                }
                else
                {
                    g.LabelEdge(u, v, null);
                    t.Note($"The link {labels[u]}-{labels[v]} now costs {cost}");
                }
                hears[u] = true;
                hears[v] = true;
                foreach (int w in new[] { u, v })
                {
                    if (!advertise.Contains(w))
                    {
                        advertise.Add(w); // tell the new neighbour, if it is one, what it can reach
                    }
                }
                advertise.Sort();
            }

            foreach (int u in advertise)
            {
                foreach (int v in neighbours[u])
                {
                    if (g.Weight(u, v) < infinity)
                    {
                        g.Inspect(u, v);
                        heard[v, u] = Advertisement(dist, via, u, v, infinity, poisonedReverse);
                        hears[v] = true;
                    }
                }
            }

            foreach (var (r, c) in marked)
            {
                table.Mark(r, c, dist[r][c] >= infinity ? "rejected" : "idle");
            }
            marked.Clear();
            advertise.Clear();
            for (int u = 0; u < n; u++)
            {
                if (!hears[u])
                {
                    continue;
                }
                bool changed = false;
                for (int d = 0; d < n; d++)
                {
                    if (d == u)
                    {
                        continue;
                    }
                    int best = infinity;
                    int hop = -1;
                    foreach (int v in neighbours[u])
                    {
                        int cost = (int)g.Weight(u, v);
                        if (cost >= infinity || heard[u, v] is null)
                        {
                            continue; // the link is down, or v has said nothing yet
                        }
                        int candidate = Math.Min(cost + heard[u, v][d], infinity);
                        if (candidate < best)
                        {
                            best = candidate;
                            hop = v;
                        }
                    }
                    if (best == dist[u][d] && hop == via[u][d])
                    {
                        continue;
                    }
                    int old = via[u][d];
                    dist[u][d] = best;
                    via[u][d] = hop;
                    changed = true;
                    table.Set(u, d, best);
                    table.Mark(u, d, "frontier");
                    marked.Add((u, d));
                    if (d == watch)
                    {
                        g.SetValue(u, best);
                        if (old != hop && old >= 0)
                        {
                            MarkRoute(g, via, watch, u, old);
                        }
                        if (old != hop && hop >= 0)
                        {
                            MarkRoute(g, via, watch, u, hop);
                        }
                    }
                }
                if (changed)
                {
                    advertise.Add(u);
                }
            }
        }
        t.Note($"Stopped after {maxRounds} rounds");
        return dist;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("frontier", "Changed");
        t.Legend("rejected", "Unreachable");
        t.Legend("tree", "Route");
        t.Legend("path", "Routing loop");
        t.Legend("target", "Destination");
        TracedGraph g = t.Graph("network", input.GetProperty("graph"));
        var changes = input.GetProperty("changes").EnumerateArray()
            .Select(c => new Change(c[0].GetInt32(), c[1].GetInt32(), c[2].GetInt32(), c[3].GetInt32())).ToList();
        DistanceVector(g, t, input.GetProperty("infinity").GetInt32(), input.GetProperty("watch").GetInt32(), changes,
            input.GetProperty("poisoned_reverse").GetBoolean(), input.GetProperty("max_rounds").GetInt32());
    }
}
