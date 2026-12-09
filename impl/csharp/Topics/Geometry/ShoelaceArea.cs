// The shoelace formula: the signed area of a polygon from the cross products of its corners.
using System.Text.Json;
using Algoviz;

namespace Topics.Geometry;

public static class ShoelaceArea
{
    /// <summary>Point names: A, B, ..., Z, then A1, B1, ...</summary>
    public static string Name(int i)
    {
        string letter = ((char)('A' + i % 26)).ToString();
        return i < 26 ? letter : letter + (i / 26);
    }

    /// <summary>
    /// Return twice the signed area of the polygon with corners (xs[i], ys[i]), listed in order.
    /// Positive when the corners run counter-clockwise, negative when they run clockwise. Each edge
    /// adds x * next y - next x * y: twice the signed area of the triangle from the origin to that edge.
    /// </summary>
    public static long Shoelace(TracedPlane plane, Tracer t, TracedGrid table, IReadOnlyList<int> xs, IReadOnlyList<int> ys)
    {
        int n = xs.Count;
        long total = 0;
        for (int i = 0; i < n; i++)
        {
            int j = (i + 1) % n;
            plane.Pair(i, j);
            int down = xs[i] * ys[j]; // one lace of the shoe: x times the next y
            int up = xs[j] * ys[i]; // the other lace: the next x times y
            int term = down - up;
            total += term;
            // The triangle from the origin to this edge counts with a plus when the edge goes
            // counter-clockwise around the origin, and with a minus when it goes clockwise.
            (double, double)[] triangle = [(0, 0), (xs[i], ys[i]), (xs[j], ys[j])];
            plane.Path("triangle", triangle, closed: true, state: term >= 0 ? "done" : "rejected");
            table.Set(i, 2, down);
            table.Set(i, 3, up);
            table.Set(i, 4, term);
            table.Set(i, 5, (int)total);
            t.Set("twice the area", total);
        }
        plane.Path("triangle", []);
        return total;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("done", "Adds area");
        t.Legend("rejected", "Takes area away");
        TracedPlane plane = t.Plane("plane", input.GetProperty("plane"));
        var xs = new List<int>();
        var ys = new List<int>();
        foreach (JsonElement corner in input.GetProperty("polygon").EnumerateArray())
        {
            xs.Add(corner[0].GetInt32());
            ys.Add(corner[1].GetInt32());
        }
        List<string> names = Enumerable.Range(0, xs.Count).Select(Name).ToList();
        for (int i = 0; i < xs.Count; i++)
        {
            plane.Add(xs[i], ys[i], names[i]);
        }
        plane.Add(0, 0, "O", "diamond");
        plane.Path("polygon", Enumerable.Range(0, xs.Count).Select(i => ((double)xs[i], (double)ys[i])), closed: true);
        TracedGrid table = t.Table("terms", names, ["x", "y", "x × next y", "next x × y", "term", "sum"]);
        for (int i = 0; i < xs.Count; i++)
        {
            table.Set(i, 0, xs[i]);
            table.Set(i, 1, ys[i]);
        }
        long total = Shoelace(plane, t, table, xs, ys);
        // Half the sum is the area, and its sign says which way round the corners go.
        t.Set("area", Math.Abs(total) / 2.0);
        t.Set("orientation", total > 0 ? "counter-clockwise" : total < 0 ? "clockwise" : "none: no area");
    }
}
