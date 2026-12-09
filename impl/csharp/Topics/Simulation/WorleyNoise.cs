// Worley noise (cellular noise): the distance from each point to the nearest of a few random feature points.
//
// Scatter feature points at random. The noise at a point p is built from F1(p), the distance to the nearest feature
// point, and F2(p), the distance to the second nearest. F1 is 0 at every feature point and rises away from it, like
// cells seen under a microscope; F2 - F1 is 0 exactly where two features are equally near, so it draws the borders
// between the cells (the Voronoi diagram) and is large in their middles. Distances are Euclidean, computed with the
// exact-everywhere `fmath`, or Manhattan (|dx| + |dy|), which makes the cells diamond-cornered.
using System.Text.Json;
using Algoviz;

namespace Topics.Simulation;

public static class WorleyNoise
{
    /// <summary>How far apart two points are that differ by (dx, dy).</summary>
    public static double Distance(string metric, double dx, double dy)
    {
        if (metric == "manhattan") return Math.Abs(dx) + Math.Abs(dy);
        double squared = dx * dx + dy * dy;
        if (squared == 0.0) return 0.0;
        return Fmath.Exp(0.5 * Fmath.Log(squared)); // the square root, the same in every language
    }

    /// <summary>
    /// The nearest and second-nearest features to (x, y) and their distances F1 and F2. Ties go to the feature listed
    /// first. With a single feature there is no second: it is -1 and F2 is F1.
    /// </summary>
    public static (int First, int Second, double F1, double F2) TwoNearest(List<(double X, double Y)> features,
                                                                          string metric, double x, double y)
    {
        int first = -1, second = -1;
        double f1 = 0.0, f2 = 0.0;
        for (int k = 0; k < features.Count; k++)
        {
            double d = Distance(metric, x - features[k].X, y - features[k].Y);
            if (first < 0 || d < f1)
            {
                (second, f2) = (first, f1);
                (first, f1) = (k, d);
            }
            else if (second < 0 || d < f2)
            {
                (second, f2) = (k, d);
            }
        }
        if (second < 0) f2 = f1;
        return (first, second, f1, f2);
    }

    /// <summary>F1 or F2 - F1 at (x, y).</summary>
    private static double Noise(List<(double X, double Y)> features, string metric, string pattern, double x, double y)
    {
        var (_, _, f1, f2) = TwoNearest(features, metric, x, y);
        return pattern == "F1" ? f1 : f2 - f1;
    }

    /// <summary>
    /// Fill the table with the noise at the centre of every unit square, moving a probe over the plane and joining it
    /// to the features it measures from, then colour the whole plane with the noise.
    /// </summary>
    public static void Worley(TracedPlane plane, TracedGrid table, List<(double X, double Y)> features, string metric,
                              string pattern, int size)
    {
        int probe = plane.Add(0.5, 0.5, "sample", "diamond");
        for (int r = 0; r < size; r++)
        {
            double y = size - r - 0.5; // the table's top row is the top of the plane
            for (int c = 0; c < size; c++)
            {
                double x = c + 0.5;
                plane.Move(probe, x, y);
                var (first, second, f1, f2) = TwoNearest(features, metric, x, y);
                plane.Pair(probe, first);
                if (pattern == "F1")
                {
                    table.SetReal(r, c, f1);
                }
                else
                {
                    if (second >= 0)
                    {
                        plane.Pair(probe, second);
                    }
                    table.SetReal(r, c, f2 - f1);
                }
            }
        }
        plane.Remove(probe);
        plane.SetField(4 * size + 1, 4 * size + 1, (x, y) => Noise(features, metric, pattern, x, y));
    }

    public static void Run(JsonElement input, Tracer t)
    {
        int size = input.GetProperty("size").GetInt32();
        var prng = new Prng(input.GetProperty("seed").GetUInt64());
        TracedPlane plane = t.Plane("noise", JsonSerializer.SerializeToElement(
            new { x_min = 0, x_max = size, y_min = 0, y_max = size }));
        var features = new List<(double X, double Y)>();
        int count = input.GetProperty("features").GetInt32();
        for (int k = 0; k < count; k++)
        {
            double x = size * prng.NextDouble();
            double y = size * prng.NextDouble();
            features.Add((x, y));
            plane.Add(x, y, $"f{k}");
        }
        var rows = Enumerable.Range(0, size).Select(r => $"{size - 1 - r}.5").ToList();
        var cols = Enumerable.Range(0, size).Select(c => $"{c}.5").ToList();
        TracedGrid table = t.Table("samples", rows, cols);
        string metric = input.GetProperty("metric").GetString()!;
        string pattern = input.GetProperty("pattern").GetString()!;
        t.Set("pattern", pattern);
        t.Set("metric", metric);
        Worley(plane, table, features, metric, pattern, size);
    }
}
