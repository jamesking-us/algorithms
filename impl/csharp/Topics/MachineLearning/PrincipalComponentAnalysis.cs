// Principal component analysis: find the direction along which the data varies most, and measure every point along it.
using System.Text.Json;
using Algoviz;

namespace Topics.MachineLearning;

public static class PrincipalComponentAnalysis
{
    /// <summary>The covariance matrix [[XX, XY], [XY, YY]], as its three different entries.</summary>
    public readonly record struct Covariance(double XX, double XY, double YY);

    /// <summary>Move the data so that its mean sits at the origin: PCA is about spread, not position.</summary>
    public static void Centre(TracedPlane plane, List<int> points)
    {
        double sumX = 0.0;
        double sumY = 0.0;
        foreach (int p in points)
        {
            sumX += plane.X(p);
            sumY += plane.Y(p);
        }
        double meanX = sumX / points.Count;
        double meanY = sumY / points.Count;
        int mean = plane.Add(meanX, meanY, "mean", "diamond");
        foreach (int p in points)
        {
            plane.Move(p, plane.X(p) - meanX, plane.Y(p) - meanY);
        }
        plane.Move(mean, 0.0, 0.0);
    }

    /// <summary>The covariance matrix of centred data.</summary>
    public static Covariance CovarianceOf(TracedPlane plane, List<int> points)
    {
        double xx = 0.0;
        double xy = 0.0;
        double yy = 0.0;
        foreach (int p in points)
        {
            xx += plane.X(p) * plane.X(p);
            xy += plane.X(p) * plane.Y(p);
            yy += plane.Y(p) * plane.Y(p);
        }
        int divisor = Math.Max(points.Count - 1, 1);
        return new Covariance(xx / divisor, xy / divisor, yy / divisor);
    }

    /// <summary>The variance of the data measured along the unit vector v: v · (C v).</summary>
    public static double VarianceAlong(Covariance c, double vx, double vy) =>
        vx * (c.XX * vx + c.XY * vy) + vy * (c.XY * vx + c.YY * vy);

    /// <summary>Two ends of the line through the origin along (vx, vy), far enough apart to cross the whole plane.</summary>
    private static List<(double X, double Y)> LineThroughOrigin(TracedPlane plane, double vx, double vy)
    {
        double reach = (plane.XMax - plane.XMin) + (plane.YMax - plane.YMin);
        return [(-reach * vx, -reach * vy), (reach * vx, reach * vy)];
    }

    /// <summary>
    /// Power iteration: multiply a vector by the matrix and rescale it to length 1, until it stops turning.
    /// Each multiplication stretches the vector most along the direction of greatest variance, so
    /// that direction takes over. Returns the unit vector it settles on.
    /// </summary>
    public static (double X, double Y) FirstComponent(
        TracedPlane plane, Tracer t, Covariance c, double startX, double startY, int maxIterations, double tolerance)
    {
        double length = Math.Sqrt(startX * startX + startY * startY);
        double vx = startX / length;
        double vy = startY / length;
        plane.Path("direction", LineThroughOrigin(plane, vx, vy));
        t.Set("variance along it", VarianceAlong(c, vx, vy));
        for (int iteration = 1; iteration <= maxIterations; iteration++)
        {
            double wx = c.XX * vx + c.XY * vy;
            double wy = c.XY * vx + c.YY * vy;
            length = Math.Sqrt(wx * wx + wy * wy);
            if (length == 0.0)
            {
                break; // no variance in this direction at all: nothing to follow
            }
            wx /= length;
            wy /= length;
            double turned = (wx - vx) * (wx - vx) + (wy - vy) * (wy - vy);
            vx = wx;
            vy = wy;
            t.Set("iteration", iteration);
            plane.Path("direction", LineThroughOrigin(plane, vx, vy));
            t.Set("variance along it", VarianceAlong(c, vx, vy));
            if (turned < tolerance * tolerance)
            {
                break;
            }
        }
        return (vx, vy);
    }

    /// <summary>Replace each point by the nearest point of the line: one coordinate along v instead of two.</summary>
    public static List<double> Project(TracedPlane plane, List<int> points, double vx, double vy)
    {
        var scores = new List<double>();
        foreach (int p in points)
        {
            double along = plane.X(p) * vx + plane.Y(p) * vy;
            plane.Move(p, along * vx, along * vy);
            scores.Add(along);
        }
        return scores;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        TracedPlane plane = t.Plane("data", input.GetProperty("plane"));
        var points = new List<int>();
        foreach (JsonElement item in input.GetProperty("points").EnumerateArray())
        {
            points.Add(plane.Add(item[0].GetDouble(), item[1].GetDouble()));
        }
        Centre(plane, points);
        Covariance c = CovarianceOf(plane, points);
        t.Set("variance of x", c.XX);
        t.Set("variance of y", c.YY);
        t.Set("covariance", c.XY);
        JsonElement start = input.GetProperty("start");
        (double vx, double vy) = FirstComponent(
            plane, t, c, start[0].GetDouble(), start[1].GetDouble(), input.GetProperty("max_iterations").GetInt32(),
            input.GetProperty("tolerance").GetDouble());
        Project(plane, points, vx, vy);
        if (c.XX + c.YY > 0.0)
        {
            t.Set("share of variance kept", VarianceAlong(c, vx, vy) / (c.XX + c.YY));
        }
    }
}
