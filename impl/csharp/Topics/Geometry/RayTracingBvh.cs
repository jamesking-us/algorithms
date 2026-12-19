// Ray tracing with a bounding-volume hierarchy, in two dimensions.
//
// A ray is cast from the eye through each point of a screen, and the question is always the same: which
// shape does it hit first? Testing every shape for every ray is too slow. The hierarchy wraps the shapes
// in boxes, and boxes in bigger boxes: a ray that misses a box cannot hit anything inside it, so one
// cheap test rules out the whole subtree. The shapes here are circles and the boxes are upright
// rectangles.
using System.Text.Json;
using Algoviz;

namespace Topics.Geometry;

public static class RayTracingBvh
{
    private const double Tau = 6.283185307179586;
    private const int Sides = 16; // a circle is drawn as a polygon of this many sides
    private const double Far = 1.0e30; // further than any ray travels

    /// <summary>The square root by Newton's iteration, written out so that all four languages get the same
    /// digits. In your own code, call the library's sqrt.</summary>
    private static double SquareRoot(double value)
    {
        if (value <= 0.0)
        {
            return 0.0;
        }
        double root = (value + 1.0) / 2.0; // never below the true root
        for (int i = 0; i < 60; i++)
        {
            root = (root + value / root) / 2.0;
        }
        return root;
    }

    /// <summary>How far along the ray from (ox, oy) in direction (dx, dy) it enters the box [x0, y0, x1, y1],
    /// in units of the direction's length; -1 if it misses. The slab test: the ray is inside the box while it
    /// is between the two vertical sides and between the two horizontal sides at once.</summary>
    private static double EntersBox(double[] box, double ox, double oy, double dx, double dy)
    {
        double near = 0.0;
        double far = Far;
        for (int axis = 0; axis < 2; axis++)
        {
            double low = box[axis];
            double high = box[axis + 2];
            double o = axis == 0 ? ox : oy;
            double d = axis == 0 ? dx : dy;
            if (d == 0.0)
            {
                if (o < low || o > high)
                {
                    return -1.0;
                }
            }
            else
            {
                double first = (low - o) / d;
                double second = (high - o) / d;
                if (first > second)
                {
                    (first, second) = (second, first);
                }
                if (first > near)
                {
                    near = first;
                }
                if (second < far)
                {
                    far = second;
                }
            }
            if (near > far)
            {
                return -1.0;
            }
        }
        return near;
    }

    /// <summary>How far along the ray it first meets the circle [cx, cy, r]; -1 if it never does. The points
    /// of the ray at distance t are on the circle where a quadratic in t is zero.</summary>
    private static double HitsCircle(double[] circle, double ox, double oy, double dx, double dy)
    {
        double fx = ox - circle[0];
        double fy = oy - circle[1];
        double a = dx * dx + dy * dy;
        double b = 2.0 * (fx * dx + fy * dy);
        double c = fx * fx + fy * fy - circle[2] * circle[2];
        double discriminant = b * b - 4.0 * a * c;
        if (discriminant < 0.0)
        {
            return -1.0;
        }
        double root = SquareRoot(discriminant);
        double t = (-b - root) / (2.0 * a);
        if (t < 0.0)
        {
            t = (-b + root) / (2.0 * a); // the eye is inside the circle
        }
        return t >= 0.0 ? t : -1.0;
    }

    /// <summary>How far along the ray it leaves the picture, for drawing a ray that hits nothing.</summary>
    private static double LeavesAt(double[] world, double ox, double oy, double dx, double dy)
    {
        double far = Far;
        for (int axis = 0; axis < 2; axis++)
        {
            double low = world[axis];
            double high = world[axis + 2];
            double o = axis == 0 ? ox : oy;
            double d = axis == 0 ? dx : dy;
            if (d != 0.0)
            {
                double first = (low - o) / d;
                double second = (high - o) / d;
                if (first > second)
                {
                    second = first;
                }
                if (second < far)
                {
                    far = second;
                }
            }
        }
        return far < Far ? far : 0.0;
    }

    /// <summary>A binary tree of boxes over the circles. Every leaf holds one circle.</summary>
    private sealed class Hierarchy
    {
        private readonly List<double[]> _circles;
        private readonly string _split;
        private readonly TracedPlane _plane;
        private readonly Tracer _t;
        private readonly TracedNodes _nodes;
        private readonly List<double[]> _box = []; // by node number
        private readonly List<int> _leaf = []; // the circle in a leaf; -1 for an inner node
        private readonly TracedNode _root;

        public int BoxTests;
        public int CircleTests;
        public int Depth; // boxes on the longest way down

        public Hierarchy(List<double[]> circles, string split, TracedPlane plane, Tracer t)
        {
            _circles = circles;
            _split = split;
            _plane = plane;
            _t = t;
            _nodes = t.Nodes("hierarchy", "tree");
            _root = Build(Enumerable.Range(0, circles.Count).ToList(), 1);
        }

        /// <summary>The smallest upright box round the given circles.</summary>
        private double[] Bounds(List<int> members)
        {
            double[] box = [Far, Far, -Far, -Far];
            foreach (int i in members)
            {
                double[] c = _circles[i];
                box = [Math.Min(box[0], c[0] - c[2]), Math.Min(box[1], c[1] - c[2]), Math.Max(box[2], c[0] + c[2]),
                    Math.Max(box[3], c[1] + c[2])];
            }
            return box;
        }

        private void DrawBox(TracedNode node, string state)
        {
            double[] b = _box[node.Id];
            _plane.Path("box " + node.Id, [(b[0], b[1]), (b[2], b[1]), (b[2], b[3]), (b[0], b[3])], closed: true,
                state: state);
        }

        /// <summary>Box the given circles, then split them in two along the axis their centres spread furthest
        /// on.</summary>
        private TracedNode Build(List<int> members, int level)
        {
            if (level > Depth)
            {
                Depth = level;
            }
            TracedNode node = members.Count == 1
                ? _nodes.Create(members[0], "c" + members[0])
                : _nodes.Create(members.Count, members.Count.ToString());
            _box.Add(Bounds(members));
            _leaf.Add(members.Count == 1 ? members[0] : -1);
            DrawBox(node, "frontier");
            if (members.Count > 1)
            {
                double xLow = Far, xHigh = -Far, yLow = Far, yHigh = -Far;
                foreach (int i in members)
                {
                    xLow = Math.Min(xLow, _circles[i][0]);
                    xHigh = Math.Max(xHigh, _circles[i][0]);
                    yLow = Math.Min(yLow, _circles[i][1]);
                    yHigh = Math.Max(yHigh, _circles[i][1]);
                }
                int axis = xHigh - xLow >= yHigh - yLow ? 0 : 1;
                List<int> ordered = members.OrderBy(i => _circles[i][axis]).ThenBy(i => i).ToList();
                int cut = ordered.Count / 2; // the median: half the circles on each side
                if (_split == "midpoint") // cut space in half instead, whatever that does to the counts
                {
                    double low = _circles[ordered[0]][axis];
                    double high = _circles[ordered[^1]][axis];
                    double middle = (low + high) / 2.0;
                    int below = ordered.Count(i => _circles[i][axis] < middle);
                    if (below > 0 && below < ordered.Count)
                    {
                        cut = below;
                    }
                }
                TracedNode left = Build(ordered.GetRange(0, cut), level + 1);
                TracedNode right = Build(ordered.GetRange(cut, ordered.Count - cut), level + 1);
                node.SetChildren([left, right]);
            }
            return node;
        }

        /// <summary>The first circle the ray hits and how far along, or (-1, -1). With `follow`, every test is
        /// shown.</summary>
        public (int Circle, double Distance) Trace(double ox, double oy, double dx, double dy, bool follow)
        {
            int best = -1;
            double bestT = -1.0;
            var stack = new List<TracedNode> { _root };
            var marked = new List<TracedNode>();
            bool told = false;
            while (stack.Count > 0)
            {
                TracedNode node = stack[^1];
                stack.RemoveAt(stack.Count - 1);
                BoxTests++;
                double entry = EntersBox(_box[node.Id], ox, oy, dx, dy);
                bool skip = entry < 0.0 || (best >= 0 && entry > bestT);
                if (follow)
                {
                    marked.Add(node);
                    _nodes.Pointer("testing", node);
                    if (skip)
                    {
                        node.Mark("target");
                        DrawBox(node, "target");
                        if (entry >= 0.0 && !told)
                        {
                            told = true;
                            _t.Note($"The ray enters this box only after its hit on circle {best}: nothing inside can be nearer");
                        }
                    }
                    else
                    {
                        node.Mark("visited");
                        DrawBox(node, "visited");
                    }
                }
                if (skip)
                {
                    continue;
                }
                int circle = _leaf[node.Id];
                if (circle >= 0)
                {
                    CircleTests++;
                    double hit = HitsCircle(_circles[circle], ox, oy, dx, dy);
                    if (hit >= 0.0 && (best < 0 || hit < bestT))
                    {
                        best = circle;
                        bestT = hit;
                        if (follow)
                        {
                            node.Mark("done");
                        }
                    }
                    continue;
                }
                TracedNode left = node.Children()[0];
                TracedNode right = node.Children()[1];
                // Look first in the child whose box centre is nearer along the ray: a hit there may rule the other out.
                if (Along(left, ox, oy, dx, dy) <= Along(right, ox, oy, dx, dy))
                {
                    stack.Add(right);
                    stack.Add(left);
                }
                else
                {
                    stack.Add(left);
                    stack.Add(right);
                }
            }
            if (follow)
            {
                _nodes.Drop("testing");
                _t.Set("boxes tested for the followed ray", marked.Count);
                foreach (TracedNode node in marked)
                {
                    node.Mark("idle");
                    DrawBox(node, "frontier");
                }
            }
            return (best, bestT);
        }

        /// <summary>How far along the ray's direction the centre of the node's box lies.</summary>
        private double Along(TracedNode node, double ox, double oy, double dx, double dy)
        {
            double[] b = _box[node.Id];
            return ((b[0] + b[2]) / 2.0 - ox) * dx + ((b[1] + b[3]) / 2.0 - oy) * dy;
        }
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("frontier", "Bounding box");
        t.Legend("visited", "Box the ray enters");
        t.Legend("target", "Box ruled out: subtree skipped");
        t.Legend("done", "Circle hit");
        t.Legend("path", "Ray");
        List<double[]> circles = input.GetProperty("circles").EnumerateArray()
            .Select(c => new[] { c[0].GetDouble(), c[1].GetDouble(), c[2].GetDouble() }).ToList();
        TracedPlane plane = t.Plane("scene", input.GetProperty("plane"));
        for (int i = 0; i < circles.Count; i++)
        {
            double[] c = circles[i];
            var outline = new List<(double X, double Y)>();
            for (int k = 0; k < Sides; k++)
            {
                outline.Add((c[0] + c[2] * Fmath.Cos(Tau * k / Sides), c[1] + c[2] * Fmath.Sin(Tau * k / Sides)));
            }
            plane.Path("circle " + i, outline, closed: true);
        }
        double ox = input.GetProperty("eye")[0].GetDouble();
        double oy = input.GetProperty("eye")[1].GetDouble();
        plane.Add(ox, oy, label: "eye", shape: "diamond");
        JsonElement screen = input.GetProperty("screen");
        double sx0 = screen[0][0].GetDouble();
        double sy0 = screen[0][1].GetDouble();
        double sx1 = screen[1][0].GetDouble();
        double sy1 = screen[1][1].GetDouble();
        plane.Path("screen", [(sx0, sy0), (sx1, sy1)]);
        var hierarchy = new Hierarchy(circles, input.GetProperty("split").GetString()!, plane, t);
        t.Set("depth of the tree", hierarchy.Depth);
        int rays = input.GetProperty("rays").GetInt32();
        JsonElement frame = input.GetProperty("plane");
        double[] world = [frame.GetProperty("x_min").GetDouble(), frame.GetProperty("y_min").GetDouble(),
            frame.GetProperty("x_max").GetDouble(), frame.GetProperty("y_max").GetDouble()];
        TracedPlot chart = t.Plot("tests", ["with the hierarchy", "one by one"], "ray", "tests");
        int followed = input.GetProperty("follow").GetInt32();
        if (followed >= 0)
        {
            double dx = sx0 + (sx1 - sx0) * followed / (rays - 1) - ox;
            double dy = sy0 + (sy1 - sy0) * followed / (rays - 1) - oy;
            t.Note($"Follow ray {followed} down the tree: test a box, and go inside only if the ray enters it");
            double reach = LeavesAt(world, ox, oy, dx, dy);
            plane.Path("ray " + followed, [(ox, oy), (ox + dx * reach, oy + dy * reach)], state: "path");
            hierarchy.Trace(ox, oy, dx, dy, true);
            hierarchy.BoxTests = 0; // this ray is traced again in its turn
            hierarchy.CircleTests = 0;
        }
        for (int ray = 0; ray < rays; ray++) // one ray through each point of the screen
        {
            double dx = sx0 + (sx1 - sx0) * ray / (rays - 1) - ox;
            double dy = sy0 + (sy1 - sy0) * ray / (rays - 1) - oy;
            int before = hierarchy.BoxTests + hierarchy.CircleTests;
            (int circle, double distance) = hierarchy.Trace(ox, oy, dx, dy, false);
            double reach = circle >= 0 ? distance : LeavesAt(world, ox, oy, dx, dy);
            plane.Path("ray " + ray, [(ox, oy), (ox + dx * reach, oy + dy * reach)], state: "path");
            if (circle >= 0)
            {
                plane.Add(ox + dx * reach, oy + dy * reach);
            }
            chart.Add("with the hierarchy", ray, hierarchy.BoxTests + hierarchy.CircleTests - before);
            chart.Add("one by one", ray, circles.Count);
            t.Set("box tests", hierarchy.BoxTests);
            t.Set("circle tests", hierarchy.CircleTests);
            t.Set("one by one would test", (ray + 1) * circles.Count);
        }
    }
}
