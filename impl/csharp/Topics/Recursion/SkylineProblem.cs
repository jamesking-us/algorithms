// The skyline problem by divide and conquer: outline each half of the buildings, then merge the two outlines.
//
// A skyline is a list of key points (x, height): from x on, until the next key point, the outline
// is at that height. It always ends at height 0.
using System.Text.Json;
using Algoviz;

namespace Topics.Recursion;

/// <summary>Computes the outline of a row of rectangular buildings and draws each merge on the plane.</summary>
public sealed class Skyline(TracedPlane plane, Tracer t, IReadOnlyList<int[]> buildings)
{
    /// <summary>Draw a skyline as a staircase: up or down at each key point, then flat to the next one.</summary>
    public static void Draw(TracedPlane plane, string name, List<(int X, int H)> keyPoints, string state)
    {
        var steps = new List<(double X, double Y)>();
        int height = 0;
        foreach (var (x, h) in keyPoints)
        {
            steps.Add((x, height));
            steps.Add((x, h));
            height = h;
        }
        plane.Path(name, steps, state: state);
    }

    /// <summary>The skyline of buildings lo..hi.</summary>
    public List<(int X, int H)> Outline(int lo, int hi)
    {
        t.Enter("skyline", [("lo", lo), ("hi", hi)]);
        List<(int X, int H)> result;
        if (lo == hi)
        {
            int[] b = buildings[lo];
            result = [(b[0], b[2]), (b[1], 0)]; // one building: up at its left wall, down at its right
        }
        else
        {
            int mid = (lo + hi) / 2;
            List<(int X, int H)> first = Outline(lo, mid);
            List<(int X, int H)> second = Outline(mid + 1, hi);
            result = Merge(first, second);
        }
        t.Exit();
        return result;
    }

    /// <summary>Sweep both skylines from left to right. At each key point the outline is the taller of the two.</summary>
    private List<(int X, int H)> Merge(List<(int X, int H)> first, List<(int X, int H)> second)
    {
        Draw(plane, "left skyline", first, "frontier");
        Draw(plane, "right skyline", second, "pivot");
        plane.Path("merged", []);
        var merged = new List<(int X, int H)>();
        int firstHeight = 0; // the height of each skyline just right of the sweep line
        int secondHeight = 0;
        int i = 0;
        int j = 0;
        while (i < first.Count || j < second.Count)
        {
            // The next key point of either skyline; at a shared x, both move on together.
            int x;
            if (j == second.Count || (i < first.Count && first[i].X < second[j].X))
            {
                x = first[i].X;
                firstHeight = first[i].H;
                i++;
            }
            else if (i == first.Count || second[j].X < first[i].X)
            {
                x = second[j].X;
                secondHeight = second[j].H;
                j++;
            }
            else
            {
                x = first[i].X;
                firstHeight = first[i].H;
                secondHeight = second[j].H;
                i++;
                j++;
            }
            plane.Path("sweep", [(x, plane.YMin), (x, plane.YMax)], state: "active");
            int height = Math.Max(firstHeight, secondHeight);
            t.Set("left height", firstHeight);
            t.Set("right height", secondHeight);
            if (merged.Count == 0 || merged[^1].H != height)
            {
                // The outline changes height here: a new key point.
                int before = merged.Count == 0 ? 0 : merged[^1].H;
                merged.Add((x, height));
                plane.Extend("merged", x, before);
                plane.Extend("merged", x, height);
            }
        }
        plane.Path("sweep", []);
        return merged;
    }
}

public static class SkylineProblem
{
    /// <summary>Return the key points of the outline of the buildings, each given as [left, right, height].</summary>
    public static List<(int X, int H)> Find(TracedPlane plane, Tracer t, IReadOnlyList<int[]> buildings)
    {
        for (int k = 0; k < buildings.Count; k++)
        {
            var (left, right, height) = (buildings[k][0], buildings[k][1], buildings[k][2]);
            plane.Path($"building {k}", [(left, 0), (right, 0), (right, height), (left, height)], closed: true, state: "rejected");
        }
        if (buildings.Count == 0)
        {
            return [];
        }
        List<(int X, int H)> result = new Skyline(plane, t, buildings).Outline(0, buildings.Count - 1);
        plane.Path("left skyline", []);
        plane.Path("right skyline", []);
        plane.Path("merged", []);
        Skyline.Draw(plane, "skyline", result, "path");
        t.Set("key points", result.Count);
        return result;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        TracedPlane plane = t.Plane("city", input.GetProperty("plane"));
        List<int[]> buildings = input.GetProperty("buildings").EnumerateArray()
            .Select(b => b.EnumerateArray().Select(v => v.GetInt32()).ToArray())
            .ToList();
        Find(plane, t, buildings);
    }
}
