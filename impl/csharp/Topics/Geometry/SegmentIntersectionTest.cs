// Do two line segments intersect? Four orientation tests, and a special case for points on one line.
using System.Text.Json;
using Algoviz;

namespace Topics.Geometry;

public static class SegmentIntersectionTest
{
    /// <summary>
    /// Which way the walk a -> b -> c turns: 1 left (counter-clockwise), -1 right, 0 not at all.
    /// It is the sign of a cross product: twice the signed area of the triangle a, b, c.
    /// </summary>
    private static int Orientation(TracedPlane plane, Tracer t, string triple, int a, int b, int c)
    {
        plane.Pair(b, c);
        double abx = plane.X(b) - plane.X(a);
        double aby = plane.Y(b) - plane.Y(a);
        double acx = plane.X(c) - plane.X(a);
        double acy = plane.Y(c) - plane.Y(a);
        double turn = abx * acy - aby * acx;
        int sign = Math.Sign(turn);
        t.Set(triple, sign > 0 ? "left turn" : sign < 0 ? "right turn" : "collinear");
        return sign;
    }

    /// <summary>Given that c is on the line through a and b: is it on the segment, between a and b?</summary>
    public static bool OnSegment(TracedPlane plane, int a, int b, int c)
    {
        double x = plane.X(c);
        double y = plane.Y(c);
        bool withinX = Math.Min(plane.X(a), plane.X(b)) <= x && x <= Math.Max(plane.X(a), plane.X(b));
        bool withinY = Math.Min(plane.Y(a), plane.Y(b)) <= y && y <= Math.Max(plane.Y(a), plane.Y(b));
        return withinX && withinY;
    }

    /// <summary>Do the segments pq and rs have at least one point in common?</summary>
    public static bool SegmentsIntersect(TracedPlane plane, Tracer t, int p, int q, int r, int s)
    {
        int pqr = Orientation(plane, t, "PQR", p, q, r);
        int pqs = Orientation(plane, t, "PQS", p, q, s);
        int rsp = Orientation(plane, t, "RSP", r, s, p);
        int rsq = Orientation(plane, t, "RSQ", r, s, q);

        // The general case: each segment has its two ends strictly on opposite sides of the other's line.
        if (pqr * pqs < 0 && rsp * rsq < 0)
        {
            t.Note("R and S are on opposite sides of PQ, and P and Q on opposite sides of RS: the segments cross");
            return true;
        }
        // The special cases: an end on the other segment's line counts only if it is on the segment itself.
        if (pqr == 0 && OnSegment(plane, p, q, r))
        {
            t.Note("R is on the line PQ and between P and Q: the segments intersect");
            return true;
        }
        if (pqs == 0 && OnSegment(plane, p, q, s))
        {
            t.Note("S is on the line PQ and between P and Q: the segments intersect");
            return true;
        }
        if (rsp == 0 && OnSegment(plane, r, s, p))
        {
            t.Note("P is on the line RS and between R and S: the segments intersect");
            return true;
        }
        if (rsq == 0 && OnSegment(plane, r, s, q))
        {
            t.Note("Q is on the line RS and between R and S: the segments intersect");
            return true;
        }
        t.Note("Neither segment crosses the other or has an end on it: the segments do not intersect");
        return false;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        TracedPlane plane = t.Plane("plane", input.GetProperty("plane"));
        int number = 0;
        foreach (JsonElement pair in input.GetProperty("pairs").EnumerateArray())
        {
            number++;
            t.Set("case", pair.GetProperty("case").GetString());
            JsonElement ends = pair.GetProperty("points");
            int p = plane.Add(ends[0][0].GetDouble(), ends[0][1].GetDouble(), "P");
            int q = plane.Add(ends[1][0].GetDouble(), ends[1][1].GetDouble(), "Q");
            int r = plane.Add(ends[2][0].GetDouble(), ends[2][1].GetDouble(), "R");
            int s = plane.Add(ends[3][0].GetDouble(), ends[3][1].GetDouble(), "S");
            (double, double)[] first = [(plane.X(p), plane.Y(p)), (plane.X(q), plane.Y(q))];
            (double, double)[] second = [(plane.X(r), plane.Y(r)), (plane.X(s), plane.Y(s))];
            plane.Path($"segment PQ of pair {number}", first);
            plane.Path($"segment RS of pair {number}", second);
            string verdict = SegmentsIntersect(plane, t, p, q, r, s) ? "done" : "rejected";
            plane.Path($"segment PQ of pair {number}", first, state: verdict);
            plane.Path($"segment RS of pair {number}", second, state: verdict);
        }
    }
}
