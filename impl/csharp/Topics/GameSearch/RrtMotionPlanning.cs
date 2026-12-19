// RRT motion planning: grow a tree from the start through free space by repeatedly picking a random
// point, finding the tree node nearest to it and taking one short step from that node towards the point.
// A step that would cross an obstacle is thrown away. When a node lands near the goal, the route is read
// back through the parents.
using System.Text.Json;
using Algoviz;

namespace Topics.GameSearch;

/// <summary>The tree being grown: every node is a point with a parent, and the start is node 0.</summary>
public sealed class RrtMotionPlanning
{
    private readonly TracedPlane _plane;
    private readonly double[][] _obstacles; // each x_min, y_min, x_max, y_max
    private readonly double[] _goal;
    private readonly double _step;
    private readonly double _goalRadius;
    private readonly double _goalBias;
    private readonly Prng _prng;
    private readonly Tracer _t;
    private readonly int _goalPoint;
    private int _probe = -1; // the plane's number for the sample being shown, once there is one

    public List<double> X { get; } = [];
    public List<double> Y { get; } = [];
    public List<int> Parent { get; } = [];
    public List<int> Point { get; } = []; // the plane's number for each node
    public int Samples { get; private set; }
    public int Blocked { get; private set; }

    public RrtMotionPlanning(TracedPlane plane, double[][] obstacles, double[] start, double[] goal, double step,
        double goalRadius, double goalBias, Prng prng, Tracer t)
    {
        _plane = plane;
        _obstacles = obstacles;
        _goal = goal;
        _step = step;
        _goalRadius = goalRadius;
        _goalBias = goalBias;
        _prng = prng;
        _t = t;
        X.Add(start[0]);
        Y.Add(start[1]);
        Parent.Add(-1);
        for (int k = 0; k < obstacles.Length; k++)
        {
            double[] box = obstacles[k];
            plane.Path($"obstacle {k + 1}", [(box[0], box[1]), (box[2], box[1]), (box[2], box[3]), (box[0], box[3])],
                closed: true, state: "visited");
        }
        Point.Add(plane.Add(start[0], start[1], "start"));
        plane.Mark(Point[0], "pivot");
        _goalPoint = plane.Add(goal[0], goal[1], "goal");
        plane.Mark(_goalPoint, "target");
    }

    /// <summary>
    /// Newton's method, written out so that every language computes the same digits: start above the
    /// root and step down until the steps stop getting smaller.
    /// </summary>
    public static double SquareRoot(double x)
    {
        if (x <= 0.0)
        {
            return 0.0;
        }
        double root = x > 1.0 ? x : 1.0;
        while (true)
        {
            double closer = 0.5 * (root + x / root);
            if (closer >= root)
            {
                return root;
            }
            root = closer;
        }
    }

    /// <summary>
    /// One pair of opposite sides: narrow the interval of s for which a + s (b - a) lies between them.
    /// False if the interval becomes empty.
    /// </summary>
    private static bool Clip(double start, double delta, double low, double high, ref double enter, ref double leave)
    {
        if (delta == 0.0)
        {
            return !(start < low || start > high); // parallel to these sides: inside them or outside
        }
        double first = (low - start) / delta;
        double second = (high - start) / delta;
        if (first > second)
        {
            (first, second) = (second, first);
        }
        if (first > enter)
        {
            enter = first;
        }
        if (second < leave)
        {
            leave = second;
        }
        return enter <= leave;
    }

    /// <summary>
    /// Whether the segment from a to b touches a rectangle. The segment is a + s (b - a) for s from 0 to 1;
    /// each pair of opposite sides admits an interval of s, and the segment touches the rectangle exactly
    /// when the two intervals and [0, 1] have a point in common.
    /// </summary>
    public static bool Crosses(double ax, double ay, double bx, double by, double[] box)
    {
        double enter = 0.0;
        double leave = 1.0;
        if (!Clip(ax, bx - ax, box[0], box[2], ref enter, ref leave))
        {
            return false;
        }
        return Clip(ay, by - ay, box[1], box[3], ref enter, ref leave);
    }

    /// <summary>A length rounded to one decimal place, for showing.</summary>
    private static double OnePlace(double value) => (int)(value * 10.0 + 0.5) / 10.0;

    /// <summary>A random point of the plane, or, with probability goalBias, the goal itself.</summary>
    private (double X, double Y) Sample()
    {
        bool towardsGoal = _prng.NextDouble() < _goalBias;
        if (towardsGoal)
        {
            return (_goal[0], _goal[1]);
        }
        double u = _prng.NextDouble();
        double v = _prng.NextDouble();
        return (_plane.XMin + u * (_plane.XMax - _plane.XMin), _plane.YMin + v * (_plane.YMax - _plane.YMin));
    }

    /// <summary>The node closest to a point, by comparing squared distances; the earliest of equals.</summary>
    private int Nearest(double x, double y)
    {
        int best = 0;
        double bestDistance = (X[0] - x) * (X[0] - x) + (Y[0] - y) * (Y[0] - y);
        for (int node = 1; node < X.Count; node++)
        {
            double distance = (X[node] - x) * (X[node] - x) + (Y[node] - y) * (Y[node] - y);
            if (distance < bestDistance)
            {
                best = node;
                bestDistance = distance;
            }
        }
        return best;
    }

    /// <summary>Whether the straight segment from a to b stays clear of every obstacle.</summary>
    private bool Free(double ax, double ay, double bx, double by)
    {
        foreach (double[] box in _obstacles)
        {
            if (Crosses(ax, ay, bx, by, box))
            {
                return false;
            }
        }
        return true;
    }

    /// <summary>
    /// One round: sample, find the nearest node, step towards the sample. Returns the new node, or
    /// -1 if the step was blocked.
    /// </summary>
    private int Extend(bool detailed)
    {
        Samples++;
        (double sx, double sy) = Sample();
        int near = Nearest(sx, sy);
        if (detailed)
        {
            if (_probe == -1)
            {
                _probe = _plane.Add(sx, sy, "sample", "diamond");
                _plane.Mark(_probe, "active");
            }
            else
            {
                _plane.Move(_probe, sx, sy);
            }
            _plane.Pair(_probe, Point[near]);
        }
        double dx = sx - X[near];
        double dy = sy - Y[near];
        double squared = dx * dx + dy * dy;
        if (squared == 0.0)
        {
            return -1; // the sample is a node already
        }
        double nx = sx;
        double ny = sy;
        if (squared > _step * _step)
        {
            double scale = _step / SquareRoot(squared);
            nx = X[near] + dx * scale;
            ny = Y[near] + dy * scale;
        }
        if (!Free(X[near], Y[near], nx, ny))
        {
            Blocked++;
            if (detailed)
            {
                _plane.Path("blocked", [(X[near], Y[near]), (nx, ny)], state: "frontier");
            }
            return -1;
        }
        X.Add(nx);
        Y.Add(ny);
        Parent.Add(near);
        Point.Add(_plane.Add(nx, ny));
        int node = X.Count - 1;
        _plane.Path($"edge {node}", [(X[near], Y[near]), (nx, ny)], state: "tree");
        return node;
    }

    private bool Reached(int node)
    {
        double dx = X[node] - _goal[0];
        double dy = Y[node] - _goal[1];
        return dx * dx + dy * dy <= _goalRadius * _goalRadius;
    }

    /// <summary>
    /// Extend the tree until a node is within reach of the goal. Returns that node, or -1 if the
    /// samples run out. The first `detail` rounds show the sample and the nearest node.
    /// </summary>
    public int Grow(int maxSamples, int detail)
    {
        for (int round = 0; round < maxSamples; round++)
        {
            bool detailed = Samples < detail;
            int node = Extend(detailed);
            if (detailed)
            {
                _t.Set("samples", Samples);
            }
            if (node != -1 && Reached(node))
            {
                return node;
            }
            if (detailed && Samples == detail)
            {
                HideSample();
                _t.Note("Every round is the same. From here on only the nodes that are added are shown");
            }
        }
        return -1;
    }

    /// <summary>Take the sample and the last blocked step off the picture.</summary>
    public void HideSample()
    {
        if (_probe != -1)
        {
            _plane.Remove(_probe);
            _probe = -1;
            if (Blocked > 0)
            {
                _plane.Path("blocked", []);
            }
        }
    }

    /// <summary>The nodes from the start to a node, read back through the parents.</summary>
    public List<int> Route(int node)
    {
        List<int> nodes = [];
        while (node != -1)
        {
            nodes.Add(node);
            node = Parent[node];
        }
        nodes.Reverse();
        return nodes;
    }

    private static double[] Reals(JsonElement list) => [.. list.EnumerateArray().Select(value => value.GetDouble())];

    /// <summary>Grow a tree for the input's map and return it with the route found (empty if there is none).</summary>
    public static (RrtMotionPlanning Tree, List<int> Route) Plan(JsonElement input, Tracer t)
    {
        t.Legend("visited", "Obstacle");
        t.Legend("tree", "Tree");
        t.Legend("pivot", "Start");
        t.Legend("target", "Goal");
        t.Legend("active", "Sample");
        t.Legend("frontier", "Blocked step");
        t.Legend("path", "Route");
        TracedPlane plane = t.Plane("space", input.GetProperty("plane"));
        var tree = new RrtMotionPlanning(plane, [.. input.GetProperty("obstacles").EnumerateArray().Select(Reals)],
            Reals(input.GetProperty("start")), Reals(input.GetProperty("goal")), input.GetProperty("step").GetDouble(),
            input.GetProperty("goal_radius").GetDouble(), input.GetProperty("goal_bias").GetDouble(),
            new Prng(input.GetProperty("seed").GetUInt64()), t);
        int last = tree.Grow(input.GetProperty("max_samples").GetInt32(), input.GetProperty("detail").GetInt32());
        tree.HideSample();
        t.Set("samples", tree.Samples);
        t.Set("nodes", tree.X.Count);
        t.Set("blocked steps", tree.Blocked);
        if (last == -1)
        {
            t.Note($"No node came within reach of the goal in {tree.Samples} samples: "
                + "that is no proof that there is no route");
            return (tree, []);
        }
        List<int> nodes = tree.Route(last);
        double length = 0.0;
        for (int k = 1; k < nodes.Count; k++)
        {
            double dx = tree.X[nodes[k]] - tree.X[nodes[k - 1]];
            double dy = tree.Y[nodes[k]] - tree.Y[nodes[k - 1]];
            length += SquareRoot(dx * dx + dy * dy);
        }
        plane.Path("route", nodes.Select(node => (tree.X[node], tree.Y[node])), state: "path");
        plane.MarkAll(nodes.Skip(1).Select(node => tree.Point[node]), "path");
        t.Set("route length", OnePlace(length));
        t.Note($"A node is within reach of the goal after {tree.Samples} samples. "
            + $"Its parents lead back to the start: a route of {nodes.Count - 1} steps");
        return (tree, nodes);
    }

    public static void Run(JsonElement input, Tracer t) => Plan(input, t);
}
