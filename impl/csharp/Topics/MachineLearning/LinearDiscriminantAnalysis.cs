// Linear discriminant analysis: the direction that best separates two classes, and a threshold on it.
//
// Fisher's idea: project the points onto a line so that the two class means land far apart while each class
// stays tightly packed. That direction is w = S_w^-1 (mean B - mean A), where S_w, the within-class scatter,
// adds up how each class spreads around its own mean. A point is put in class B when its projection lies past
// the midpoint of the two projected means. Principal component analysis, which ignores the classes, is drawn
// for comparison: it follows the spread of all the points, which need not separate them at all.
using System.Text.Json;
using Algoviz;

namespace Topics.MachineLearning;

public static class LinearDiscriminantAnalysis
{
    private static readonly string[] Names = ["A", "B"];

    /// <summary>The symmetric scatter matrix [[XX, XY], [XY, YY]], as its three different entries.</summary>
    public readonly record struct Scatter(double XX, double XY, double YY);

    /// <summary>The mean of the points of class k.</summary>
    public static (double X, double Y) ClassMean(TracedPlane plane, List<int> points, List<int> labels, int k)
    {
        double sumX = 0.0;
        double sumY = 0.0;
        int count = 0;
        for (int i = 0; i < points.Count; i++)
        {
            if (labels[i] == k)
            {
                sumX += plane.X(points[i]);
                sumY += plane.Y(points[i]);
                count++;
            }
        }
        return (sumX / count, sumY / count);
    }

    /// <summary>S_w: for every point, the outer product of its offset from its own class mean, summed.</summary>
    public static Scatter WithinScatter(
        TracedPlane plane, TracedGrid scatter, List<int> points, List<int> labels, (double X, double Y)[] means)
    {
        double xx = 0.0;
        double xy = 0.0;
        double yy = 0.0;
        for (int i = 0; i < points.Count; i++)
        {
            (double meanX, double meanY) = means[labels[i]];
            double dx = plane.X(points[i]) - meanX;
            double dy = plane.Y(points[i]) - meanY;
            xx += dx * dx;
            xy += dx * dy;
            yy += dy * dy;
        }
        scatter.SetReal(0, 0, xx);
        scatter.SetReal(0, 1, xy);
        scatter.SetReal(1, 0, xy);
        scatter.SetReal(1, 1, yy);
        return new Scatter(xx, xy, yy);
    }

    /// <summary>
    /// w = S_w^-1 d for the difference d of the means, scaled to length 1. The inverse of [[a, b], [b, c]] is
    /// [[c, -b], [-b, a]] / (a c - b^2). If S_w cannot be inverted (every class lies on a line), the difference
    /// of the means itself is used.
    /// </summary>
    public static (double X, double Y) FisherDirection(Scatter s, double dx, double dy)
    {
        double det = s.XX * s.YY - s.XY * s.XY;
        double wx = dx;
        double wy = dy;
        if (det > 0.0)
        {
            wx = (s.YY * dx - s.XY * dy) / det;
            wy = (s.XX * dy - s.XY * dx) / det;
        }
        double length = Math.Sqrt(wx * wx + wy * wy);
        return length == 0.0 ? (1.0, 0.0) : (wx / length, wy / length);
    }

    /// <summary>
    /// The direction of greatest spread of all the points together, ignoring the classes. For the covariance
    /// [[a, b], [b, c]] the largest eigenvalue is m + sqrt(((a - c) / 2)^2 + b^2) with m = (a + c) / 2, and
    /// (b, lambda - a) or (lambda - c, b) points along it.
    /// </summary>
    public static (double X, double Y) PrincipalDirection(TracedPlane plane, List<int> points)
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
        double a = 0.0;
        double b = 0.0;
        double c = 0.0;
        foreach (int p in points)
        {
            double dx = plane.X(p) - meanX;
            double dy = plane.Y(p) - meanY;
            a += dx * dx;
            b += dx * dy;
            c += dy * dy;
        }
        double half = (a - c) / 2.0;
        double largest = (a + c) / 2.0 + Math.Sqrt(half * half + b * b);
        (double vx, double vy) = a >= c ? (largest - c, b) : (b, largest - a);
        double length = Math.Sqrt(vx * vx + vy * vy);
        return length == 0.0 ? (1.0, 0.0) : (vx / length, vy / length);
    }

    /// <summary>Two ends of the line through (cx, cy) along (vx, vy), far enough apart to cross the whole plane.</summary>
    private static List<(double X, double Y)> LineAlong(TracedPlane plane, double cx, double cy, double vx, double vy)
    {
        double reach = (plane.XMax - plane.XMin) + (plane.YMax - plane.YMin);
        return [(cx - reach * vx, cy - reach * vy), (cx + reach * vx, cy + reach * vy)];
    }

    /// <summary>
    /// Put each point in class B when its projection lies past the midpoint of the projected means. Returns the
    /// points that land in the wrong class.
    /// </summary>
    public static List<int> Misclassified(
        TracedPlane plane, List<int> points, List<int> labels, (double X, double Y)[] means, double vx, double vy)
    {
        double threshold = ((means[0].X + means[1].X) / 2.0) * vx + ((means[0].Y + means[1].Y) / 2.0) * vy;
        bool bHigh = (means[1].X - means[0].X) * vx + (means[1].Y - means[0].Y) * vy >= 0.0; // which side is B?
        var wrong = new List<int>();
        for (int i = 0; i < points.Count; i++)
        {
            double along = plane.X(points[i]) * vx + plane.Y(points[i]) * vy;
            int guess = (along > threshold) == bHigh ? 1 : 0;
            if (guess != labels[i])
            {
                wrong.Add(points[i]);
            }
        }
        return wrong;
    }

    /// <summary>Move every point to the nearest point of the line through (cx, cy) along v: one number instead of two.</summary>
    public static void Project(TracedPlane plane, List<int> points, double cx, double cy, double vx, double vy)
    {
        foreach (int p in points)
        {
            double along = (plane.X(p) - cx) * vx + (plane.Y(p) - cy) * vy;
            plane.Move(p, cx + along * vx, cy + along * vy);
        }
    }

    /// <summary>Find the discriminant direction and its decision boundary, compare it with PCA's, and project onto it.</summary>
    public static (double X, double Y) Lda(TracedPlane plane, TracedGrid scatter, Tracer t, List<int> points, List<int> labels)
    {
        (double X, double Y)[] means = [ClassMean(plane, points, labels, 0), ClassMean(plane, points, labels, 1)];
        for (int k = 0; k < 2; k++)
        {
            int centre = plane.Add(means[k].X, means[k].Y, $"mean {Names[k]}", "diamond");
            plane.Group(centre, k);
        }
        Scatter s = WithinScatter(plane, scatter, points, labels, means);

        (double wx, double wy) = FisherDirection(s, means[1].X - means[0].X, means[1].Y - means[0].Y);
        double midX = (means[0].X + means[1].X) / 2.0;
        double midY = (means[0].Y + means[1].Y) / 2.0;
        plane.Path("LDA direction", LineAlong(plane, midX, midY, wx, wy), false, "path");
        t.Set("threshold", midX * wx + midY * wy);
        // The boundary is the line through the midpoint at right angles to w: one side is A, the other B.
        plane.Path("boundary", LineAlong(plane, midX, midY, -wy, wx), false, "done");
        List<int> wrong = Misclassified(plane, points, labels, means, wx, wy);
        if (wrong.Count > 0)
        {
            plane.MarkAll(wrong, "rejected");
        }
        t.Set("errors along LDA", wrong.Count);

        (double px, double py) = PrincipalDirection(plane, points);
        plane.Path("PCA direction", LineAlong(plane, midX, midY, px, py), false, "visited");
        t.Set("errors along PCA", Misclassified(plane, points, labels, means, px, py).Count);

        Project(plane, points, midX, midY, wx, wy);
        return (wx, wy);
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("path", "LDA direction");
        t.Legend("done", "Boundary");
        t.Legend("visited", "PCA direction");
        t.Legend("rejected", "Misclassified");
        TracedPlane plane = t.Plane("data", input.GetProperty("plane"));
        var points = new List<int>();
        var labels = new List<int>();
        for (int k = 0; k < 2; k++)
        {
            foreach (JsonElement item in input.GetProperty("classes")[k].EnumerateArray())
            {
                int p = plane.Add(item[0].GetDouble(), item[1].GetDouble());
                plane.Group(p, k);
                points.Add(p);
                labels.Add(k);
            }
        }
        TracedGrid scatter = t.Table("within-class scatter", ["x", "y"], ["x", "y"]);
        Lda(plane, scatter, t, points, labels);
    }
}
