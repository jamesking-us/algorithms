// Hierarchical clustering: start with every point on its own and keep merging the two closest clusters.
using System.Text.Json;
using Algoviz;

namespace Topics.MachineLearning;

public static class HierarchicalClustering
{
    private const string Letters = "ABCDEFGHIJKLMNOPQRSTUVWXYZ";

    private static double SquaredDistance(TracedPlane plane, int a, int b)
    {
        double dx = plane.X(a) - plane.X(b);
        double dy = plane.Y(a) - plane.Y(b);
        return dx * dx + dy * dy;
    }

    /// <summary>The number to two decimal places without trailing zeros, written the same way in every language.</summary>
    public static string Decimal(double value)
    {
        long hundredths = (long)Math.Floor(Math.Abs(value) * 100.0 + 0.5);
        string text = (hundredths / 100).ToString();
        if (hundredths % 100 != 0)
        {
            text += "." + (hundredths % 100 / 10);
            if (hundredths % 10 != 0)
            {
                text += hundredths % 10;
            }
        }
        return value < 0.0 && hundredths > 0 ? "-" + text : text;
    }

    /// <summary>Single linkage keeps the nearer of two distances, complete linkage the farther.</summary>
    private static double Linked(string linkage, double a, double b) => linkage == "single" ? Math.Min(a, b) : Math.Max(a, b);

    /// <summary>Whether a distance is a better witness than the best so far: nearer for single linkage, farther for complete.</summary>
    private static bool Beats(string linkage, double distance, double best) =>
        linkage == "single" ? distance < best : distance > best;

    /// <summary>The two points, one from each cluster, whose distance is the clusters' linkage distance.</summary>
    private static (int P, int Q) Witnesses(TracedPlane plane, string linkage, List<int> first, List<int> second)
    {
        (int P, int Q) best = (first[0], second[0]);
        double bestDistance = SquaredDistance(plane, first[0], second[0]);
        foreach (int p in first)
        {
            foreach (int q in second)
            {
                double distance = SquaredDistance(plane, p, q);
                if (Beats(linkage, distance, bestDistance))
                {
                    best = (p, q);
                    bestDistance = distance;
                }
            }
        }
        return best;
    }

    /// <summary>Merge clusters until <paramref name="clusters"/> are left, and return them.</summary>
    /// <remarks>
    /// The table keeps the distance between every two clusters, in the row of the lower-numbered
    /// one. When clusters i and j merge, the result takes row i, row j is emptied, and the new
    /// cluster's distance to every other cluster comes from the two old ones (Lance-Williams).
    /// </remarks>
    public static List<List<int>> Agglomerate(TracedPlane plane, TracedGrid table, TracedNodes tree, Tracer t,
        List<int> points, string linkage, int clusters)
    {
        int n = points.Count;
        var members = new List<List<int>>();
        var roots = new List<TracedNode?>();
        for (int i = 0; i < n; i++)
        {
            members.Add([points[i]]);
            roots.Add(tree.Create(1, Letters[i].ToString()));
        }
        bool[] alive = new bool[n];
        Array.Fill(alive, true);

        // Measure every pair once. Distances are squared: squaring keeps their order, so every merge is the same.
        for (int i = 0; i < n; i++)
        {
            for (int j = i + 1; j < n; j++)
            {
                plane.Pair(points[i], points[j]);
                table.SetReal(i, j, SquaredDistance(plane, points[i], points[j]));
            }
        }

        int left = n;
        int merges = 0;
        while (left > clusters)
        {
            // The closest two clusters still alive; the first such pair in reading order wins a tie.
            int bestI = -1;
            int bestJ = -1;
            for (int i = 0; i < n; i++)
            {
                for (int j = i + 1; j < n; j++)
                {
                    if (alive[i] && alive[j] && (bestI < 0 || table.RealValue(i, j) < table.RealValue(bestI, bestJ)))
                    {
                        bestI = i;
                        bestJ = j;
                    }
                }
            }
            double distance = table.GetReal(bestI, bestJ);
            table.Mark(bestI, bestJ, "path");
            t.Set("merge distance", distance);
            (int p, int q) = Witnesses(plane, linkage, members[bestI], members[bestJ]);
            plane.Pair(p, q);
            merges++;
            plane.Path("merge " + merges, [(plane.X(p), plane.Y(p)), (plane.X(q), plane.Y(q))]);

            TracedNode node = tree.Create(members[bestI].Count + members[bestJ].Count, Decimal(distance));
            node.SetChild("a", roots[bestI]);
            node.SetChild("b", roots[bestJ]);
            roots[bestI] = node;
            roots[bestJ] = null;
            members[bestI] = [.. members[bestI], .. members[bestJ]];
            alive[bestJ] = false;
            left--;

            // The merged cluster's distance to each other cluster, then row and column j are no longer needed.
            for (int c = 0; c < n; c++)
            {
                if (alive[c] && c != bestI)
                {
                    double toI = table.GetReal(Math.Min(bestI, c), Math.Max(bestI, c));
                    double toJ = table.GetReal(Math.Min(bestJ, c), Math.Max(bestJ, c));
                    table.SetReal(Math.Min(bestI, c), Math.Max(bestI, c), Linked(linkage, toI, toJ));
                }
            }
            for (int c = 0; c < n; c++)
            {
                if (alive[c] || c == bestI)
                {
                    table.Clear(Math.Min(bestJ, c), Math.Max(bestJ, c));
                }
            }
            table.Mark(bestI, bestJ, "idle");
        }

        var result = new List<List<int>>();
        for (int i = 0; i < n; i++)
        {
            if (alive[i])
            {
                foreach (int p in members[i])
                {
                    plane.Group(p, result.Count);
                }
                result.Add(members[i]);
            }
        }
        return result;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("path", "Closest pair");
        TracedPlane plane = t.Plane("data", input.GetProperty("plane"));
        var points = new List<int>();
        var names = new List<string>();
        foreach (JsonElement at in input.GetProperty("points").EnumerateArray())
        {
            string name = Letters[points.Count].ToString();
            points.Add(plane.Add(at[0].GetDouble(), at[1].GetDouble(), name));
            names.Add(name);
        }
        TracedGrid table = t.Table("distances", names, names);
        TracedNodes tree = t.Nodes("dendrogram", "tree");
        string linkage = input.GetProperty("linkage").GetString()!;
        t.Set("linkage", linkage);
        Agglomerate(plane, table, tree, t, points, linkage, input.GetProperty("clusters").GetInt32());
    }
}
