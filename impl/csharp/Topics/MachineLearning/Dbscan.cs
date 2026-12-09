// DBSCAN: grow each cluster outward from points with enough close neighbours; what no cluster reaches is noise.
using System.Text.Json;
using Algoviz;

namespace Topics.MachineLearning;

/// <summary>One run of DBSCAN over the points of a plane.</summary>
public sealed class Dbscan(TracedPlane plane, TracedQueue queue, Tracer t, List<int> points, double eps, int minPoints)
{
    public const int Unvisited = -2;
    public const int Noise = -1;

    private readonly int[] _labels = Enumerable.Repeat(Unvisited, points.Count).ToArray(); // the cluster of each point, or Noise
    private readonly bool[] _core = new bool[points.Count];
    private int _clusters;

    /// <summary>Every point within eps of point p, p itself included, in input order.</summary>
    public static List<int> Neighbours(TracedPlane plane, List<int> points, int p, double eps)
    {
        var near = new List<int>();
        for (int q = 0; q < points.Count; q++)
        {
            double dx = plane.X(points[q]) - plane.X(points[p]);
            double dy = plane.Y(points[q]) - plane.Y(points[p]);
            if (dx * dx + dy * dy <= eps * eps)
            {
                near.Add(q);
            }
        }
        return near;
    }

    /// <summary>Positions around a circle, close enough together to draw it.</summary>
    private static List<(double X, double Y)> Circle(double cx, double cy, double radius)
    {
        const int Sides = 40;
        var around = new List<(double X, double Y)>();
        for (int s = 0; s < Sides; s++)
        {
            double angle = 2.0 * Fmath.Pi * s / Sides;
            around.Add((cx + radius * Fmath.Cos(angle), cy + radius * Fmath.Sin(angle)));
        }
        return around;
    }

    public bool IsCore(int p) => _core[p];

    /// <summary>Count the points within eps of p. With at least minPoints, p is a core point: return them. Otherwise null.</summary>
    private List<int>? DenseAround(int p)
    {
        int centre = points[p];
        string reach = "reach of point " + p;
        plane.Path(reach, Circle(plane.X(centre), plane.Y(centre), eps), closed: true);
        List<int> near = Neighbours(plane, points, p, eps);
        t.Set("neighbours", near.Count);
        if (near.Count < minPoints)
        {
            plane.Path(reach, []);
            return null;
        }
        _core[p] = true;
        return near;
    }

    /// <summary>The neighbours of a core point belong to its cluster. Those not seen before will be examined in turn.</summary>
    private void Claim(List<int> near, int cluster)
    {
        foreach (int q in near)
        {
            if (_labels[q] == Noise)
            {
                // Seen before and found not to be a core point: it joins as a border point, and the search stops there.
                _labels[q] = cluster;
                plane.Mark(points[q], "idle");
                plane.Group(points[q], cluster);
            }
            else if (_labels[q] == Unvisited)
            {
                _labels[q] = cluster;
                plane.Group(points[q], cluster);
                plane.Mark(points[q], "frontier");
                queue.Push(q);
            }
        }
    }

    /// <summary>Label every point with the number of its cluster, or with Noise.</summary>
    public int[] Cluster()
    {
        for (int p = 0; p < points.Count; p++)
        {
            if (_labels[p] != Unvisited)
            {
                continue;
            }
            List<int>? near = DenseAround(p);
            if (near is null)
            {
                _labels[p] = Noise; // for now: a cluster found later may still reach it
                plane.Mark(points[p], "rejected");
                continue;
            }
            // A core point that belongs to no cluster yet starts a new one.
            int cluster = _clusters;
            _clusters++;
            t.Set("clusters", _clusters);
            _labels[p] = cluster;
            plane.Group(points[p], cluster);
            Claim(near, cluster);
            while (!queue.IsEmpty)
            {
                int q = queue.Pop();
                plane.Mark(points[q], "idle");
                near = DenseAround(q);
                if (near is not null)
                {
                    Claim(near, cluster); // a core point: the cluster grows through it
                }
            }
        }
        return _labels;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        TracedPlane plane = t.Plane("data", input.GetProperty("plane"));
        var points = new List<int>();
        foreach (JsonElement item in input.GetProperty("points").EnumerateArray())
        {
            points.Add(plane.Add(item[0].GetDouble(), item[1].GetDouble()));
        }
        TracedQueue queue = t.Queue("to visit");
        double eps = input.GetProperty("eps").GetDouble();
        int minPoints = input.GetProperty("min_points").GetInt32();
        t.Set("eps", eps);
        t.Set("min_points", minPoints);
        var search = new Dbscan(plane, queue, t, points, eps, minPoints);
        int[] labels = search.Cluster();
        t.Set("neighbours", null);
        t.Set("core points", Enumerable.Range(0, points.Count).Count(search.IsCore));
        t.Set("border points", Enumerable.Range(0, points.Count).Count(p => labels[p] != Noise && !search.IsCore(p)));
        t.Set("noise points", labels.Count(label => label == Noise));
    }
}
