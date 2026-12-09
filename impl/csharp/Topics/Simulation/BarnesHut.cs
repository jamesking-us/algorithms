// Barnes-Hut: a quadtree that knows the mass and centre of mass of every square, and a force computation that
// treats a far-away square as one body.
using System.Text.Json;
using Algoviz;

namespace Topics.Simulation;

public sealed class BarnesHut
{
    /// <summary>
    /// A square of the plane, x &lt;= px &lt; x + size and y &lt;= py &lt; y + size, with the total mass of the
    /// bodies in it and their mass-weighted coordinate sums (whole numbers, so the tree is exact). A leaf holds at
    /// most one body; a square that has split holds none itself, and its four children cover it.
    /// </summary>
    private sealed class Square(int number, int x, int y, int size)
    {
        public int Number { get; } = number;
        public int X { get; } = x;
        public int Y { get; } = y;
        public int Size { get; } = size;
        public int Body { get; set; } = -1;
        public long Mass { get; set; }
        public long MassX { get; set; }
        public long MassY { get; set; }
        public List<Square> Children { get; } = [];

        public List<(double X, double Y)> Corners() => [(X, Y), (X + Size, Y), (X + Size, Y + Size), (X, Y + Size)];

        public bool Holds(int px, int py) => X <= px && px < X + Size && Y <= py && py < Y + Size;
    }

    private readonly Tracer _t;
    private readonly TracedPlane _plane;
    private readonly List<int> _xs;
    private readonly List<int> _ys;
    private readonly List<int> _masses;
    private readonly List<Square> _squares = [];
    private readonly Square _root;
    private int _target;
    private double _theta;
    private double _arrow;
    private double _ax;
    private double _ay;

    public int Interactions { get; private set; }

    public BarnesHut(Tracer t, TracedPlane plane, List<int> xs, List<int> ys, List<int> masses, int size)
    {
        (_t, _plane, _xs, _ys, _masses) = (t, plane, xs, ys, masses);
        _root = NewSquare(0, 0, size);
    }

    /// <summary>Body names: A, B, ..., Z, then A1, B1, ...</summary>
    public static string Name(int i)
    {
        string letter = ((char)('A' + i % 26)).ToString();
        return i < 26 ? letter : letter + (i / 26);
    }

    private Square NewSquare(int x, int y, int size)
    {
        var square = new Square(_squares.Count, x, y, size);
        _squares.Add(square);
        Draw("square", square, "rejected");
        return square;
    }

    /// <summary>Outline a square. The walk outlines the squares it opens or groups afresh, on top of the tree.</summary>
    private void Draw(string kind, Square square, string state) =>
        _plane.Path($"{kind} {square.Number}", square.Corners(), closed: true, state: state);

    /// <summary>Which child holds the body: 0 south-west, 1 south-east, 2 north-west, 3 north-east.</summary>
    private int Quadrant(Square square, int b)
    {
        int half = square.Size / 2;
        int east = _xs[b] >= square.X + half ? 1 : 0;
        int north = _ys[b] >= square.Y + half ? 2 : 0;
        return east + north;
    }

    private void AddMass(Square square, int b)
    {
        square.Mass += _masses[b];
        square.MassX += (long)_masses[b] * _xs[b];
        square.MassY += (long)_masses[b] * _ys[b];
    }

    // -- building ------------------------------------------------------------------

    /// <summary>
    /// Walk down from the root, adding the body's mass to every square on the way, to an empty leaf. A leaf that
    /// already holds a body splits, and both carry on down until they are apart.
    /// </summary>
    public void Insert(int b)
    {
        Square square = _root;
        while (true)
        {
            AddMass(square, b);
            if (square.Children.Count > 0)
            {
                square = square.Children[Quadrant(square, b)];
            }
            else if (square.Body == -1)
            {
                square.Body = b;
                return;
            }
            else
            {
                Split(square);
                square = square.Children[Quadrant(square, b)];
            }
        }
    }

    private void Split(Square square)
    {
        int half = square.Size / 2;
        for (int k = 0; k < 4; k++)
        {
            square.Children.Add(NewSquare(square.X + half * (k % 2), square.Y + half * (k / 2), half));
        }
        int old = square.Body;
        square.Body = -1;
        Square child = square.Children[Quadrant(square, old)];
        child.Body = old;
        AddMass(child, old);
        _t.Set("squares", _squares.Count);
    }

    // -- the force on one body -----------------------------------------------------

    /// <summary>
    /// The pull on the target: m * (dx, dy) / r^2 from every body, the two-dimensional law of gravity, with a
    /// far-away square standing in for all its bodies at their centre of mass.
    /// </summary>
    public (double X, double Y) Force(int target, double theta, double arrow)
    {
        (_target, _theta, _arrow) = (target, theta, arrow);
        _ax = 0.0;
        _ay = 0.0;
        Interactions = 0;
        Visit(_root);
        return (_ax, _ay);
    }

    private void Visit(Square square)
    {
        if (square.Mass == 0 || square.Body == _target)
        {
            return;  // an empty square pulls nothing, and the target does not pull itself
        }
        int tx = _xs[_target];
        int ty = _ys[_target];
        if (square.Body >= 0)
        {
            int b = square.Body;
            Pull(_masses[b], _xs[b] - tx, _ys[b] - ty);
            _plane.Mark(b, "visited");
            TracePull();
            return;
        }
        double cx = (double)square.MassX / square.Mass;
        double cy = (double)square.MassY / square.Mass;
        double dx = cx - tx;
        double dy = cy - ty;
        double d2 = dx * dx + dy * dy;
        double side = square.Size;
        // Far enough when side / distance < theta; squared, so no square root is needed. A square that holds the
        // target is always opened: its centre of mass includes the target itself.
        if (!square.Holds(tx, ty) && side * side < _theta * _theta * d2)
        {
            Pull(square.Mass, dx, dy);
            Draw("group", square, "done");
            var inside = new List<int>();
            Collect(square, inside);
            _plane.MarkAll(inside, "tree");
            int centre = _plane.Add(cx, cy, null, "diamond");
            _plane.Mark(centre, "done");
            TracePull();
            return;
        }
        Draw("opened", square, "frontier");
        foreach (Square child in square.Children)
        {
            Visit(child);
        }
    }

    private void Pull(long mass, double dx, double dy)
    {
        double d2 = dx * dx + dy * dy;
        _ax += mass * dx / d2;
        _ay += mass * dy / d2;
        Interactions++;
    }

    private void TracePull()
    {
        double tx = _xs[_target];
        double ty = _ys[_target];
        _plane.Path("force", [(tx, ty), (tx + _arrow * _ax, ty + _arrow * _ay)], state: "path");
        _t.Set("interactions", Interactions);
    }

    /// <summary>The bodies in a square, untraced, in tree order.</summary>
    private static void Collect(Square square, List<int> output)
    {
        if (square.Body >= 0)
        {
            output.Add(square.Body);
        }
        foreach (Square child in square.Children)
        {
            Collect(child, output);
        }
    }

    public static void Run(JsonElement input, Tracer t)
    {
        int size = input.GetProperty("size").GetInt32();
        TracedPlane plane = t.Plane("plane", JsonSerializer.SerializeToElement(new { x_min = 0, x_max = size, y_min = 0, y_max = size }));
        t.Legend("active", "Target");
        t.Legend("visited", "Pulls directly");
        t.Legend("tree", "Pulls as a group");
        t.Legend("frontier", "Opened");
        t.Legend("done", "Centre of mass");
        var xs = new List<int>();
        var ys = new List<int>();
        var masses = new List<int>();
        foreach (JsonElement body in input.GetProperty("bodies").EnumerateArray())
        {
            xs.Add(body[0].GetInt32());
            ys.Add(body[1].GetInt32());
            masses.Add(body[2].GetInt32());
        }
        int n = xs.Count;
        int target = input.GetProperty("target").GetInt32();
        double theta = input.GetProperty("theta").GetDouble();
        t.Set("theta", theta);
        var tree = new BarnesHut(t, plane, xs, ys, masses, size);
        for (int b = 0; b < n; b++)
        {
            // past 26 bodies the labels would crowd the picture
            plane.Add(xs[b], ys[b], n <= 26 ? $"{Name(b)} ({masses[b]})" : null);
            tree.Insert(b);
        }
        plane.Mark(target, "active");
        t.Set("direct sum", n - 1);
        double arrow = input.GetProperty("arrow").GetDouble();
        double ex = 0.0;
        double ey = 0.0;
        for (int b = 0; b < n; b++)  // the exact sum over every other body, for comparison
        {
            if (b == target)
            {
                continue;
            }
            double dx = xs[b] - xs[target];
            double dy = ys[b] - ys[target];
            double d2 = dx * dx + dy * dy;
            ex += masses[b] * dx / d2;
            ey += masses[b] * dy / d2;
        }
        double tx = xs[target];
        double ty = ys[target];
        plane.Path("exact", [(tx, ty), (tx + arrow * ex, ty + arrow * ey)], state: "pivot");
        t.Set("exact x", ex);
        t.Set("exact y", ey);
        t.Set("interactions", 0);
        (double ax, double ay) = tree.Force(target, theta, arrow);
        t.Set("force x", ax);
        t.Set("force y", ay);
    }
}
