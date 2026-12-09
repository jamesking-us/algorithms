// k-means: split points into k groups by moving each group's centroid to the mean of its points.
using System.Text.Json;
using Algoviz;

namespace Topics.MachineLearning;

public static class KMeans
{
    /// <summary>The squared straight-line distance between two points of the plane.</summary>
    private static double SquaredDistance(TracedPlane plane, int a, int b)
    {
        double dx = plane.X(a) - plane.X(b);
        double dy = plane.Y(a) - plane.Y(b);
        return dx * dx + dy * dy;
    }

    /// <summary>Initialisation: start each centroid on a different data point, chosen at random.</summary>
    public static List<int> ChooseCentroids(TracedPlane plane, List<int> points, int k, Prng prng)
    {
        List<int> order = Enumerable.Range(0, points.Count).ToList();
        prng.Shuffle(order);
        var centroids = new List<int>();
        for (int c = 0; c < k; c++)
        {
            int start = points[order[c]];
            int centroid = plane.Add(plane.X(start), plane.Y(start), $"centre {c + 1}", "diamond");
            plane.Group(centroid, c);
            centroids.Add(centroid);
        }
        return centroids;
    }

    /// <summary>The index of the centroid closest to the point; the earliest one if several are equally close.</summary>
    private static int Nearest(TracedPlane plane, int point, List<int> centroids)
    {
        int best = 0;
        double bestDistance = 0.0;
        for (int c = 0; c < centroids.Count; c++)
        {
            plane.Pair(point, centroids[c]);
            double distance = SquaredDistance(plane, point, centroids[c]);
            if (c == 0 || distance < bestDistance)
            {
                best = c;
                bestDistance = distance;
            }
        }
        return best;
    }

    /// <summary>What k-means reduces: the sum of squared distances from every point to its own centroid.</summary>
    private static double TotalError(TracedPlane plane, List<int> points, List<int> centroids, int[] assignment)
    {
        double total = 0.0;
        for (int i = 0; i < points.Count; i++)
        {
            total += SquaredDistance(plane, points[i], centroids[assignment[i]]);
        }
        return total;
    }

    /// <summary>Move the centroids until no point changes group. Return the group of each point.</summary>
    public static int[] Cluster(TracedPlane plane, TracedPlot chart, Tracer t, List<int> points, List<int> centroids,
        int maxRounds)
    {
        int[] assignment = new int[points.Count];
        Array.Fill(assignment, -1);
        for (int round = 1; round <= maxRounds; round++)
        {
            t.Set("round", round);
            // Assignment step: every point joins the group of its nearest centroid.
            int changed = 0;
            for (int i = 0; i < points.Count; i++)
            {
                int group = Nearest(plane, points[i], centroids);
                if (group != assignment[i])
                {
                    assignment[i] = group;
                    plane.Group(points[i], group);
                    changed++;
                }
            }
            t.Set("changed", changed);
            chart.Add("error", round, TotalError(plane, points, centroids, assignment));
            if (changed == 0)
            {
                t.Note("No point changed group, so no centroid will move: finished");
                break;
            }

            // Update step: every centroid moves to the mean of its group.
            for (int c = 0; c < centroids.Count; c++)
            {
                double sumX = 0.0;
                double sumY = 0.0;
                int count = 0;
                for (int i = 0; i < points.Count; i++)
                {
                    if (assignment[i] == c)
                    {
                        sumX += plane.X(points[i]);
                        sumY += plane.Y(points[i]);
                        count++;
                    }
                }
                if (count == 0)
                {
                    continue; // a centroid that lost all its points stays where it is
                }
                double meanX = sumX / count;
                double meanY = sumY / count;
                if (meanX != plane.X(centroids[c]) || meanY != plane.Y(centroids[c]))
                {
                    plane.Move(centroids[c], meanX, meanY);
                }
            }
        }
        return assignment;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        TracedPlane plane = t.Plane("data", input.GetProperty("plane"));
        var points = new List<int>();
        foreach (JsonElement point in input.GetProperty("points").EnumerateArray())
        {
            points.Add(plane.Add(point[0].GetDouble(), point[1].GetDouble()));
        }
        TracedPlot chart = t.Plot("error", ["error"], "round", "squared distance");
        List<int> centroids = ChooseCentroids(plane, points, input.GetProperty("k").GetInt32(),
            new Prng(input.GetProperty("seed").GetUInt64()));
        Cluster(plane, chart, t, points, centroids, input.GetProperty("max_rounds").GetInt32());
    }
}
