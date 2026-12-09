// k-medoids (PAM): pick k of the points as centres, then keep making the one swap of a centre for a point that lowers the total distance most.
using System.Text.Json;
using Algoviz;

namespace Topics.MachineLearning;

public static class KMedoids
{
    /// <summary>Manhattan distance: k-medoids works with any measure of dissimilarity, and this one needs no square root.</summary>
    private static double Distance(TracedPlane plane, int a, int b) =>
        Math.Abs(plane.X(a) - plane.X(b)) + Math.Abs(plane.Y(a) - plane.Y(b));

    /// <summary>The index of the medoid closest to the point; the earliest one if several are equally close.</summary>
    private static int Nearest(TracedPlane plane, int point, List<int> medoids)
    {
        int best = 0;
        for (int c = 1; c < medoids.Count; c++)
        {
            if (Distance(plane, point, medoids[c]) < Distance(plane, point, medoids[best]))
            {
                best = c;
            }
        }
        return best;
    }

    /// <summary>What PAM reduces: the sum of the distances from every point to its nearest medoid.</summary>
    private static double TotalCost(TracedPlane plane, List<int> points, List<int> medoids)
    {
        double total = 0.0;
        foreach (int p in points)
        {
            total += Distance(plane, p, medoids[Nearest(plane, p, medoids)]);
        }
        return total;
    }

    /// <summary>Make the best improving swap until none improves. Return the medoids.</summary>
    public static List<int> Cluster(TracedPlane plane, TracedPlot chart, Tracer t, List<int> points, List<int> medoids,
        List<int> markers, int maxSwaps)
    {
        int[] groups = new int[points.Count];
        Array.Fill(groups, -1);
        for (int swap = 0; swap <= maxSwaps; swap++)
        {
            // Everyone joins the nearest medoid; show the total distance this costs.
            for (int i = 0; i < points.Count; i++)
            {
                int group = Nearest(plane, points[i], medoids);
                if (group != groups[i])
                {
                    groups[i] = group;
                    plane.Group(points[i], group);
                }
            }
            double cost = TotalCost(plane, points, medoids);
            t.Set("cost", cost);
            chart.Add("cost", swap, cost);
            if (swap == maxSwaps)
            {
                break;
            }

            // Try every swap of a medoid for a point that is not one, and remember the cheapest.
            double bestCost = cost;
            int bestC = -1;
            int bestPoint = -1;
            for (int c = 0; c < medoids.Count; c++)
            {
                foreach (int p in points)
                {
                    if (medoids.Contains(p))
                    {
                        continue;
                    }
                    plane.Pair(medoids[c], p);
                    var trial = new List<int>(medoids);
                    trial[c] = p;
                    double trialCost = TotalCost(plane, points, trial);
                    t.Set("candidate cost", trialCost);
                    if (trialCost < bestCost)
                    {
                        bestCost = trialCost;
                        bestC = c;
                        bestPoint = p;
                    }
                }
            }
            t.Set("candidate cost", null);
            if (bestC < 0)
            {
                t.Note("No swap lowers the total distance: finished");
                break;
            }
            medoids[bestC] = bestPoint;
            plane.Move(markers[bestC], plane.X(bestPoint), plane.Y(bestPoint));
        }
        return medoids;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        TracedPlane plane = t.Plane("data", input.GetProperty("plane"));
        var points = new List<int>();
        foreach (JsonElement at in input.GetProperty("points").EnumerateArray())
        {
            points.Add(plane.Add(at[0].GetDouble(), at[1].GetDouble()));
        }
        TracedPlot chart = t.Plot("cost", ["cost"], "swap", "total distance");

        // Start from k different points chosen at random.
        List<int> order = Enumerable.Range(0, points.Count).ToList();
        new Prng(input.GetProperty("seed").GetUInt64()).Shuffle(order);
        var medoids = new List<int>();
        var markers = new List<int>();
        int k = input.GetProperty("k").GetInt32();
        for (int c = 0; c < k; c++)
        {
            int medoid = points[order[c]];
            medoids.Add(medoid);
            int marker = plane.Add(plane.X(medoid), plane.Y(medoid), $"medoid {c + 1}", "diamond");
            plane.Group(marker, c);
            markers.Add(marker);
        }
        Cluster(plane, chart, t, points, medoids, markers, input.GetProperty("max_swaps").GetInt32());
    }
}
