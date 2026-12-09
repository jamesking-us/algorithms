// Mean shift: move a window to the mean of the points inside it until it stops; where it stops is a peak of the density.
using System.Text.Json;
using Algoviz;

namespace Topics.MachineLearning;

public static class MeanShift
{
    private const int Sides = 32;

    /// <summary>A polygon of Sides corners standing in for the window's edge.</summary>
    private static List<(double X, double Y)> Circle(double x, double y, double radius)
    {
        var corners = new List<(double X, double Y)>();
        for (int k = 0; k < Sides; k++)
        {
            double angle = 2.0 * Fmath.Pi * k / Sides;
            corners.Add((x + radius * Fmath.Cos(angle), y + radius * Fmath.Sin(angle)));
        }
        return corners;
    }

    /// <summary>The density that a flat window climbs: every point within `reach` adds 1 - (distance / reach)².</summary>
    public static double Density(List<double> xs, List<double> ys, double reach, double x, double y)
    {
        double total = 0.0;
        for (int i = 0; i < xs.Count; i++)
        {
            double dx = x - xs[i];
            double dy = y - ys[i];
            double closeness = 1.0 - (dx * dx + dy * dy) / (reach * reach);
            if (closeness > 0.0)
            {
                total += closeness;
            }
        }
        return total;
    }

    /// <summary>The mean of the points within `reach` of (x, y), and how many there are. Distances are compared squared.</summary>
    public static (double X, double Y, int Count) WindowMean(List<double> xs, List<double> ys, double reach, double x, double y)
    {
        double sumX = 0.0;
        double sumY = 0.0;
        int count = 0;
        for (int i = 0; i < xs.Count; i++)
        {
            double dx = xs[i] - x;
            double dy = ys[i] - y;
            if (dx * dx + dy * dy <= reach * reach)
            {
                sumX += xs[i];
                sumY += ys[i];
                count++;
            }
        }
        if (count == 0)
        {
            return (x, y, 0);
        }
        return (sumX / count, sumY / count, count);
    }

    /// <summary>Climb from every point in turn. Return the number of the peak each point climbs to.</summary>
    public static List<int> Climb(TracedPlane plane, Tracer t, List<int> points, double reach, int maxSteps)
    {
        List<double> xs = points.Select(p => plane.X(p)).ToList();
        List<double> ys = points.Select(p => plane.Y(p)).ToList();
        var peaks = new List<int>();
        var assignment = new List<int>();
        for (int i = 0; i < points.Count; i++)
        {
            plane.Mark(points[i], "active");
            double x = xs[i];
            double y = ys[i];
            int climber = plane.Add(x, y, null, "diamond");
            plane.Path("window", Circle(x, y, reach), closed: true, state: "active");
            plane.Path("climb", [(x, y)], state: "path");
            for (int step = 1; step <= maxSteps; step++)
            {
                (double nextX, double nextY, int count) = WindowMean(xs, ys, reach, x, y);
                t.Set("in window", count);
                if (nextX == x && nextY == y)
                {
                    break; // the window is already centred on the mean of what it holds: a peak
                }
                x = nextX;
                y = nextY;
                plane.Move(climber, x, y);
                plane.Extend("climb", x, y);
                plane.Path("window", Circle(x, y, reach), closed: true, state: "active");
            }

            // Peaks closer together than half a window are the same peak, reached by different routes.
            int found = -1;
            for (int k = 0; k < peaks.Count; k++)
            {
                double dx = plane.X(peaks[k]) - x;
                double dy = plane.Y(peaks[k]) - y;
                if (found < 0 && dx * dx + dy * dy < reach * reach / 4.0)
                {
                    found = k;
                }
            }
            if (found < 0)
            {
                found = peaks.Count;
                peaks.Add(climber);
                plane.Group(climber, found);
                t.Set("peaks", peaks.Count);
            }
            else
            {
                plane.Remove(climber);
            }
            plane.Mark(points[i], "idle");
            plane.Group(points[i], found);
            assignment.Add(found);
        }
        plane.Path("window", []);
        plane.Path("climb", []);
        return assignment;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("active", "Window");
        t.Legend("path", "Climb");
        TracedPlane plane = t.Plane("data", input.GetProperty("plane"));
        var xs = new List<double>();
        var ys = new List<double>();
        foreach (JsonElement at in input.GetProperty("points").EnumerateArray())
        {
            xs.Add(at[0].GetDouble());
            ys.Add(at[1].GetDouble());
        }
        double reach = input.GetProperty("bandwidth").GetDouble();
        plane.SetField(31, 31, (x, y) => Density(xs, ys, reach, x, y), input.GetProperty("relief").GetBoolean());
        var points = new List<int>();
        for (int i = 0; i < xs.Count; i++)
        {
            points.Add(plane.Add(xs[i], ys[i]));
        }
        t.Set("bandwidth", reach);
        Climb(plane, t, points, reach, input.GetProperty("max_steps").GetInt32());
    }
}
