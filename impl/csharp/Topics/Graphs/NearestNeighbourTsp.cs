// Nearest-neighbour tour: always travel to the closest city not yet visited, then improve the tour with 2-opt.
using System.Text.Json;
using Algoviz;

namespace Topics.Graphs;

public static class NearestNeighbourTsp
{
    /// <summary>The length of the closed tour, including the leg from the last city back to the first.</summary>
    public static int TourLength(TracedGraph g, List<int> tour)
    {
        int total = 0;
        for (int i = 0; i < tour.Count; i++)
        {
            total += (int)g.Weight(tour[i], tour[(i + 1) % tour.Count]);
        }
        return total;
    }

    /// <summary>Build a tour from start by always moving to the nearest unvisited city. Ties go to the earlier edge.</summary>
    public static List<int> NearestNeighbour(TracedGraph g, Tracer t, int start)
    {
        bool[] visited = new bool[g.Size];
        var tour = new List<int> { start };
        visited[start] = true;
        g.MarkNode(start, "active");
        g.SetValue(start, 1);
        int current = start;
        int length = 0;
        while (tour.Count < g.Size)
        {
            int nearest = -1;
            foreach (int v in g.Neighbors(current))
            {
                if (!visited[v] && (nearest == -1 || g.Weight(current, v) < g.Weight(current, nearest)))
                {
                    nearest = v;
                }
            }
            g.MarkNode(current, "done");
            g.MarkEdge(current, nearest, "path");
            visited[nearest] = true;
            tour.Add(nearest);
            g.SetValue(nearest, tour.Count);
            g.MarkNode(nearest, "active");
            length += (int)g.Weight(current, nearest);
            t.Set("tour length", length);
            current = nearest;
        }
        g.MarkNode(current, "done");
        g.MarkEdge(current, start, "path"); // every city is visited: go home
        length += (int)g.Weight(current, start);
        t.Set("tour length", length);
        return tour;
    }

    /// <summary>Exchange two legs of the tour for two shorter ones, again and again, until no exchange helps.</summary>
    public static void TwoOpt(TracedGraph g, Tracer t, List<int> tour)
    {
        int n = tour.Count;
        int length = TourLength(g, tour);
        bool improved = true;
        while (improved)
        {
            improved = false;
            for (int i = 0; i < n - 2; i++)
            {
                for (int j = i + 2; j < n; j++)
                {
                    if (i == 0 && j == n - 1)
                    {
                        continue; // these two legs meet at the first city: there is nothing to exchange
                    }
                    int a = tour[i], b = tour[i + 1];
                    int c = tour[j], d = tour[(j + 1) % n];
                    g.MarkEdge(a, b, "active");
                    g.MarkEdge(c, d, "active");
                    // Replace the legs a-b and c-d by a-c and b-d: is that shorter?
                    g.Inspect(a, c);
                    g.Inspect(b, d);
                    int change = (int)(g.Weight(a, c) + g.Weight(b, d) - g.Weight(a, b) - g.Weight(c, d));
                    if (change < 0)
                    {
                        g.MarkEdge(a, b, "idle");
                        g.MarkEdge(c, d, "idle");
                        g.MarkEdge(a, c, "path");
                        g.MarkEdge(b, d, "path");
                        tour.Reverse(i + 1, j - i); // the cities from b to c, in reverse
                        for (int k = i + 1; k <= j; k++)
                        {
                            g.SetValue(tour[k], k + 1);
                        }
                        length += change;
                        t.Set("tour length", length);
                        improved = true;
                    }
                    else
                    {
                        g.MarkEdge(a, b, "path");
                        g.MarkEdge(c, d, "path");
                    }
                }
            }
        }
    }

    /// <summary>Return a tour through every city, starting and ending at start.</summary>
    public static List<int> PlanTour(TracedGraph g, Tracer t, int start)
    {
        List<int> tour = NearestNeighbour(g, t, start);
        int greedy = TourLength(g, tour);
        t.Set("nearest-neighbour length", greedy);
        t.Note($"The nearest-neighbour tour is {greedy} long. Now try every exchange of two legs");
        TwoOpt(g, t, tour);
        int shorter = greedy - TourLength(g, tour);
        if (shorter > 0)
        {
            t.Note($"No exchange helps any more: 2-opt made the tour {shorter} shorter");
        }
        else
        {
            t.Note("No exchange helps: the nearest-neighbour tour was already 2-optimal");
        }
        return tour;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        TracedGraph g = t.Graph("map", input.GetProperty("graph"));
        PlanTour(g, t, input.GetProperty("start").GetInt32());
    }
}
