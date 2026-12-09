// Point in polygon by ray casting: shoot a ray to the right and count the edges it crosses.
using System.Text.Json;
using Algoviz;

namespace Topics.Geometry;

public static class PointInPolygon
{
    /// <summary>Point names: A, B, ..., Z, then A1, B1, ...</summary>
    public static string Name(int i)
    {
        string letter = ((char)('A' + i % 26)).ToString();
        return i < 26 ? letter : letter + (i / 26);
    }

    /// <summary>
    /// Is the point inside the polygon? The polygon lists the corners in order; the last joins the first.
    /// A point exactly on the boundary may be reported either way.
    /// </summary>
    public static bool Inside(TracedPlane plane, Tracer t, IReadOnlyList<(double X, double Y)> polygon, int point)
    {
        double x = plane.X(point);
        double y = plane.Y(point);
        plane.Path("ray", [(x, y), (plane.XMax, y)], state: "active");
        int crossings = 0;
        var marks = new List<int>();
        t.Set("crossings", crossings);
        for (int i = 0; i < polygon.Count; i++)
        {
            (double ax, double ay) = polygon[i];
            (double bx, double by) = polygon[(i + 1) % polygon.Count];
            plane.Path("edge", [(ax, ay), (bx, by)], state: "frontier");
            // The half-open rule: an end exactly level with the point counts as below it. An edge then
            // meets the ray's line only if exactly one of its ends is above, and a level edge never does.
            if ((ay > y) != (by > y))
            {
                // Where the edge is level with the point. It is a crossing if that is to the right.
                double levelX = ax + (y - ay) * (bx - ax) / (by - ay);
                if (levelX > x)
                {
                    crossings++;
                    marks.Add(plane.Add(levelX, y, shape: "diamond"));
                    t.Set("crossings", crossings);
                }
            }
        }
        // Each crossing passes from inside to outside or back, and far to the right is outside.
        bool odd = crossings % 2 == 1;
        plane.Mark(point, odd ? "done" : "rejected");
        if (marks.Count > 0)
        {
            plane.RemoveAll(marks);
        }
        return odd;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        TracedPlane plane = t.Plane("plane", input.GetProperty("plane"));
        List<(double X, double Y)> polygon = input.GetProperty("polygon").EnumerateArray()
            .Select(corner => (corner[0].GetDouble(), corner[1].GetDouble()))
            .ToList();
        plane.Path("polygon", polygon, closed: true);
        int count = 0;
        foreach (JsonElement query in input.GetProperty("queries").EnumerateArray())
        {
            int point = plane.Add(query[0].GetDouble(), query[1].GetDouble(), Name(count));
            Inside(plane, t, polygon, point);
            count++;
        }
        plane.Path("edge", []);
        plane.Path("ray", []);
    }
}
