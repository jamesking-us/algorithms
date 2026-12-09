// A k-d tree in two dimensions: split at the median on x, then on y, and search by pruning whole cells.
using System.Text.Json;
using Algoviz;

namespace Topics.Trees;

/// <summary>
/// Points in a 2-d tree. A node at even depth splits its cell with a vertical line through its
/// point and compares x; a node at odd depth splits with a horizontal line and compares y. Points
/// on the low side of the line (equal coordinates included) are in the left subtree, points on
/// the high side in the right subtree.
/// </summary>
public sealed class KdTree(Tracer t, TracedPlane plane, List<int> xs, List<int> ys)
{
    private const int X = 0;
    private const int Steps = 36; // corners of the polygon drawn for a circle
    private const double Turn = 6.283185307179586 / Steps;

    private readonly Tracer _t = t;
    private readonly TracedNodes _nodes = t.Nodes("tree", "tree");
    private readonly List<int> _point = []; // the point each node holds, by node number
    private readonly List<int> _axis = []; // the coordinate each node compares
    private readonly List<List<(double X, double Y)>> _line = []; // each node's splitting line, for drawing
    private TracedNode? _root;
    private int _measured;
    private int _pruned;
    private int _best = -1;
    private int _bestD2;

    /// <summary>Point names: A, B, ..., Z, then A1, B1, ...</summary>
    public static string Name(int i)
    {
        string letter = ((char)('A' + i % 26)).ToString();
        return i < 26 ? letter : letter + (i / 26);
    }

    /// <summary>A circle around (cx, cy) through (px, py), as a polygon: no square root is needed.</summary>
    public static List<(double X, double Y)> Circle(double cx, double cy, double px, double py)
    {
        double dx = px - cx;
        double dy = py - cy;
        var corners = new List<(double X, double Y)>();
        for (int k = 0; k < Steps; k++)
        {
            double c = Fmath.Cos(k * Turn);
            double s = Fmath.Sin(k * Turn);
            corners.Add((cx + (dx * c - dy * s), cy + (dx * s + dy * c)));
        }
        return corners;
    }

    public int Coord(int p, int axis) => axis == X ? xs[p] : ys[p];

    // -- building ---------------------------------------------------------------------

    /// <summary>Build the tree over the points. <paramref name="box"/> is the plane: x_lo, y_lo, x_hi, y_hi.</summary>
    public void Build(List<int> points, int[] box)
    {
        _root = Build(points, 0, box, null, "");
        _nodes.Pointer("root", _root);
    }

    /// <summary>Make the subtree for the points in one cell and hang it from <paramref name="parent"/> on <paramref name="side"/>.</summary>
    private TracedNode? Build(List<int> points, int depth, int[] box, TracedNode? parent, string side)
    {
        if (points.Count == 0)
        {
            return null;
        }
        int axis = depth % 2;
        plane.MarkAll(points, "frontier");
        // The median in this coordinate; ties are broken by the other coordinate, then by number.
        List<int> ordered = [.. points.OrderBy(p => Coord(p, axis)).ThenBy(p => Coord(p, 1 - axis)).ThenBy(p => p)];
        int middle = ordered.Count / 2;
        int p = ordered[middle];
        plane.Mark(p, "pivot");
        int xLo = box[0], yLo = box[1], xHi = box[2], yHi = box[3];
        List<(double X, double Y)> line;
        int[] lowBox, highBox;
        if (axis == X)
        {
            line = [(xs[p], yLo), (xs[p], yHi)];
            lowBox = [xLo, yLo, xs[p], yHi];
            highBox = [xs[p], yLo, xHi, yHi];
        }
        else
        {
            line = [(xLo, ys[p]), (xHi, ys[p])];
            lowBox = [xLo, yLo, xHi, ys[p]];
            highBox = [xLo, ys[p], xHi, yHi];
        }
        plane.Path("split " + Name(p), line);

        TracedNode node = _nodes.Create(p, Name(p));
        node.Note(axis == X ? "x" : "y");
        _point.Add(p);
        _axis.Add(axis);
        _line.Add(line);
        parent?.SetChild(side, node);
        plane.Mark(p, "done");

        Build(ordered.GetRange(0, middle), depth + 1, lowBox, node, "left");
        Build(ordered.GetRange(middle + 1, ordered.Count - middle - 1), depth + 1, highBox, node, "right");
        return node;
    }

    // -- nearest neighbour ------------------------------------------------------------

    private int Distance2(int p, int qx, int qy)
    {
        int dx = xs[p] - qx;
        int dy = ys[p] - qy;
        return dx * dx + dy * dy;
    }

    /// <summary>The point nearest to (qx, qy), which is point <paramref name="q"/> of the plane. Squared distances only.</summary>
    public int Nearest(int q, int qx, int qy)
    {
        _best = -1;
        _bestD2 = 0;
        Nearest(_root, q, qx, qy);
        _nodes.Drop("cur");
        return _best;
    }

    private void Nearest(TracedNode? node, int q, int qx, int qy)
    {
        if (node is null)
        {
            return;
        }
        int p = _point[node.Id];
        int axis = _axis[node.Id];
        _nodes.Pointer("cur", node);
        plane.Pair(q, p);
        int d2 = Distance2(p, qx, qy);
        _measured++;
        _t.Set("measured", _measured);
        if (_best < 0 || d2 < _bestD2)
        {
            if (_best >= 0)
            {
                plane.Mark(_best, "visited");
            }
            _best = p;
            _bestD2 = d2;
            plane.Mark(p, "path");
            plane.Path("best", [(qx, qy), (xs[p], ys[p])], state: "path");
            plane.Path("reach", Circle(qx, qy, xs[p], ys[p]), closed: true, state: "frontier");
            _t.Set("best", Name(p));
            _t.Set("best d²", d2);
        }
        else
        {
            plane.Mark(p, "visited");
        }
        node.Mark("visited");

        // Search the side of the line the query is on first: the best is most likely there.
        int gap = (axis == X ? qx : qy) - Coord(p, axis);
        TracedNode? nearer = gap < 0 ? node.Left : node.Right;
        TracedNode? farther = gap < 0 ? node.Right : node.Left;
        Nearest(nearer, q, qx, qy);
        if (farther is null)
        {
            return;
        }
        // The far side can only hold a nearer point if the line is nearer than the best so far.
        _nodes.Pointer("cur", node);
        plane.Path("split " + Name(p), _line[node.Id], state: "active");
        int distance = Math.Abs(gap);
        if (gap * gap < _bestD2)
        {
            _t.Note($"The line through {Name(p)} is {distance} away: {distance}² = {gap * gap} < {_bestD2}, the best d², so a nearer point may lie beyond it");
            plane.Path("split " + Name(p), _line[node.Id]);
            Nearest(farther, q, qx, qy);
        }
        else
        {
            _t.Note($"The line through {Name(p)} is {distance} away: {distance}² = {gap * gap} ≥ {_bestD2}, the best d², so skip everything beyond it");
            plane.Path("split " + Name(p), _line[node.Id]);
            Prune(farther);
        }
    }

    // -- range search -----------------------------------------------------------------

    /// <summary>Every point inside the rectangle x_lo, y_lo, x_hi, y_hi, edges included.</summary>
    public List<int> Search(int[] box)
    {
        var found = new List<int>();
        Search(_root, box, found);
        _nodes.Drop("cur");
        return found;
    }

    private void Search(TracedNode? node, int[] box, List<int> found)
    {
        if (node is null)
        {
            return;
        }
        int p = _point[node.Id];
        int axis = _axis[node.Id];
        int xLo = box[0], yLo = box[1], xHi = box[2], yHi = box[3];
        _nodes.Pointer("cur", node);
        plane.Probe(p);
        _measured++;
        _t.Set("measured", _measured);
        if (xLo <= xs[p] && xs[p] <= xHi && yLo <= ys[p] && ys[p] <= yHi)
        {
            found.Add(p);
            plane.Mark(p, "path");
            node.Mark("path");
            _t.Set("found", found.Count);
        }
        else
        {
            plane.Mark(p, "visited");
            node.Mark("visited");
        }
        // The left subtree is on the low side of the line, the right subtree on the high side.
        int c = Coord(p, axis);
        int lo = axis == X ? xLo : yLo;
        int hi = axis == X ? xHi : yHi;
        if (lo <= c)
        {
            Search(node.Left, box, found);
        }
        else
        {
            Prune(node.Left);
        }
        if (c <= hi)
        {
            Search(node.Right, box, found);
        }
        else
        {
            Prune(node.Right);
        }
    }

    // -- shared -----------------------------------------------------------------------

    /// <summary>Skip a whole subtree: none of its points is looked at.</summary>
    private void Prune(TracedNode? node)
    {
        if (node is null)
        {
            return;
        }
        var skipped = new List<int>();
        Collect(node, skipped);
        _nodes.Pointer("cur", node);
        node.Mark("rejected");
        plane.MarkAll(skipped, "rejected");
        _pruned += skipped.Count;
        _t.Set("skipped", _pruned);
    }

    /// <summary>The points of a subtree, untraced.</summary>
    private void Collect(TracedNode? node, List<int> output)
    {
        if (node is null)
        {
            return;
        }
        output.Add(_point[node.Id]);
        Collect(node.Left, output);
        Collect(node.Right, output);
    }

    public static void Run(JsonElement input, Tracer t)
    {
        JsonElement spec = input.GetProperty("plane");
        TracedPlane plane = t.Plane("plane", spec);
        var xs = new List<int>();
        var ys = new List<int>();
        foreach (JsonElement point in input.GetProperty("points").EnumerateArray())
        {
            xs.Add(point[0].GetInt32());
            ys.Add(point[1].GetInt32());
        }
        var points = new List<int>();
        for (int i = 0; i < xs.Count; i++)
        {
            points.Add(plane.Add(xs[i], ys[i], Name(i)));
        }
        var tree = new KdTree(t, plane, xs, ys);
        tree.Build(points, [spec.GetProperty("x_min").GetInt32(), spec.GetProperty("y_min").GetInt32(),
            spec.GetProperty("x_max").GetInt32(), spec.GetProperty("y_max").GetInt32()]);
        t.Set("points", points.Count);

        if (input.TryGetProperty("nearest", out JsonElement nearest))
        {
            int qx = nearest[0].GetInt32();
            int qy = nearest[1].GetInt32();
            plane.MarkAll(points, "idle");
            int q = plane.Add(qx, qy, "q", "diamond");
            plane.Mark(q, "target");
            tree.Nearest(q, qx, qy);
        }
        if (input.TryGetProperty("range", out JsonElement range))
        {
            int[] box = [range[0].GetInt32(), range[1].GetInt32(), range[2].GetInt32(), range[3].GetInt32()];
            plane.MarkAll(points, "idle");
            plane.Path("range", [(box[0], box[1]), (box[2], box[1]), (box[2], box[3]), (box[0], box[3])],
                closed: true, state: "target");
            tree.Search(box);
        }
    }
}
