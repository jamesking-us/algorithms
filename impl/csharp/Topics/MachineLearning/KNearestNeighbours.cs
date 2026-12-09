// k-nearest neighbours: classify a new point by a vote among the k labelled points closest to it.
using System.Text.Json;
using Algoviz;

namespace Topics.MachineLearning;

public static class KNearestNeighbours
{
    /// <summary>The squared straight-line distance between two points of the plane.</summary>
    private static double SquaredDistance(TracedPlane plane, int a, int b)
    {
        double dx = plane.X(a) - plane.X(b);
        double dy = plane.Y(a) - plane.Y(b);
        return dx * dx + dy * dy;
    }

    /// <summary>The indices of the k points nearest the query, nearest first. Of two equally near, the earlier comes first.</summary>
    public static List<int> KNearest(TracedPlane plane, int query, List<int> points, int k)
    {
        var nearest = new List<int>();
        var distances = new List<double>();
        for (int i = 0; i < points.Count; i++)
        {
            plane.Pair(query, points[i]);
            double distance = SquaredDistance(plane, query, points[i]);
            // Find where this point belongs among the nearest found so far.
            int place = nearest.Count;
            while (place > 0 && distance < distances[place - 1])
            {
                place--;
            }
            if (place < k)
            {
                nearest.Insert(place, i);
                distances.Insert(place, distance);
                plane.Mark(points[i], "frontier");
                if (nearest.Count > k)
                {
                    plane.Mark(points[nearest[k]], "idle");
                    nearest.RemoveAt(k);
                    distances.RemoveAt(k);
                }
            }
        }
        return nearest;
    }

    /// <summary>Positions around a circle, close enough together to draw it.</summary>
    private static List<(double X, double Y)> Circle(double cx, double cy, double radius)
    {
        const int Sides = 48;
        var around = new List<(double X, double Y)>();
        for (int s = 0; s < Sides; s++)
        {
            double angle = 2.0 * Fmath.Pi * s / Sides;
            around.Add((cx + radius * Fmath.Cos(angle), cy + radius * Fmath.Sin(angle)));
        }
        return around;
    }

    /// <summary>Return the class most common among the k nearest points. A tie goes to the tied class with the nearest point.</summary>
    public static int Classify(TracedPlane plane, Tracer t, int query, List<int> points, List<int> labels, int k)
    {
        List<int> neighbours = KNearest(plane, query, points, k);
        int farthest = points[neighbours[^1]];
        double reach = Math.Sqrt(SquaredDistance(plane, query, farthest));
        plane.Path("reach", Circle(plane.X(query), plane.Y(query), reach), closed: true);
        plane.MarkAll(neighbours.Select(i => points[i]), "idle");

        int[] votes = new int[labels.Max() + 1];
        foreach (int i in neighbours)
        {
            plane.Probe(points[i]);
            votes[labels[i]]++;
            t.Set($"votes for group {labels[i] + 1}", votes[labels[i]]);
        }

        int winner = labels[neighbours[0]];
        foreach (int i in neighbours) // nearest first, so on equal votes the nearer class is kept
        {
            if (votes[labels[i]] > votes[winner])
            {
                winner = labels[i];
            }
        }
        plane.Group(query, winner);
        return winner;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        TracedPlane plane = t.Plane("data", input.GetProperty("plane"));
        var points = new List<int>();
        var labels = new List<int>();
        foreach (JsonElement item in input.GetProperty("points").EnumerateArray())
        {
            int label = item[2].GetInt32();
            int point = plane.Add(item[0].GetDouble(), item[1].GetDouble());
            plane.Group(point, label);
            points.Add(point);
            labels.Add(label);
        }
        JsonElement at = input.GetProperty("query");
        int query = plane.Add(at[0].GetDouble(), at[1].GetDouble(), "query", "diamond");
        int k = input.GetProperty("k").GetInt32();
        t.Set("k", k);
        Classify(plane, t, query, points, labels, k);
    }
}
