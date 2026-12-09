// A point-region (bucket) quadtree: squares that split into four when they hold too many points, and a range search that skips squares.
using System.Text.Json;
using Algoviz;

namespace Topics.Trees;

public sealed class Quadtree
{
    /// <summary>
    /// A square of the plane: x &lt;= px &lt; x + size and y &lt;= py &lt; y + size. A leaf holds up to
    /// <c>capacity</c> points. A square that has split holds none itself: its four children,
    /// south-west, south-east, north-west and north-east, cover it exactly.
    /// </summary>
    public sealed class Square(int number, int x, int y, int size, int depth)
    {
        public int Number { get; } = number;
        public int X { get; } = x;
        public int Y { get; } = y;
        public int Size { get; } = size;
        public int Depth { get; } = depth;
        public List<int> Points { get; set; } = [];
        public List<Square> Children { get; } = [];

        public List<(double X, double Y)> Corners() => [(X, Y), (X + Size, Y), (X + Size, Y + Size), (X, Y + Size)];
    }

    private readonly Tracer _t;
    private readonly TracedPlane _plane;
    private readonly List<int> _xs;
    private readonly List<int> _ys;
    private readonly int _capacity;
    private readonly List<Square> _squares = [];
    private readonly Square _root;
    private int _deepest;
    private int _looked;

    public Quadtree(Tracer t, TracedPlane plane, List<int> xs, List<int> ys, int size, int capacity)
    {
        (_t, _plane, _xs, _ys, _capacity) = (t, plane, xs, ys, capacity);
        _root = NewSquare(0, 0, size, 0);
    }

    /// <summary>Point names: A, B, ..., Z, then A1, B1, ...</summary>
    public static string Name(int i)
    {
        string letter = ((char)('A' + i % 26)).ToString();
        return i < 26 ? letter : letter + (i / 26);
    }

    public IReadOnlyList<Square> Squares => _squares;

    private Square NewSquare(int x, int y, int size, int depth)
    {
        var square = new Square(_squares.Count, x, y, size, depth);
        _squares.Add(square);
        Draw(square, null);
        return square;
    }

    private void Draw(Square square, string? state) =>
        _plane.Path($"square {square.Number}", square.Corners(), closed: true, state: state);

    /// <summary>Which child holds the point: 0 south-west, 1 south-east, 2 north-west, 3 north-east.</summary>
    private int Quadrant(Square square, int p)
    {
        int half = square.Size / 2;
        int east = _xs[p] >= square.X + half ? 1 : 0;
        int north = _ys[p] >= square.Y + half ? 2 : 0;
        return east + north;
    }

    // -- inserting --------------------------------------------------------------------

    /// <summary>Walk down to the leaf whose square holds the point; split it while it is full.</summary>
    public void Insert(int p)
    {
        Square square = _root;
        while (square.Children.Count > 0)
        {
            square = square.Children[Quadrant(square, p)];
        }
        Draw(square, "active");
        while (square.Points.Count == _capacity)
        {
            Split(square);
            Draw(square, null);
            square = square.Children[Quadrant(square, p)];
            Draw(square, "active");
        }
        square.Points.Add(p);
        _plane.Mark(p, "done");
        Draw(square, null);
    }

    /// <summary>Give a full square four children and hand its points down to them.</summary>
    private void Split(Square square)
    {
        int half = square.Size / 2;
        _t.Note($"The square at ({square.X}, {square.Y}) is full: split it into four of side {half}");
        for (int k = 0; k < 4; k++)
        {
            int x = square.X + half * (k % 2);
            int y = square.Y + half * (k / 2);
            square.Children.Add(NewSquare(x, y, half, square.Depth + 1));
        }
        foreach (int q in square.Points)
        {
            square.Children[Quadrant(square, q)].Points.Add(q);
        }
        square.Points = [];
        _deepest = Math.Max(_deepest, square.Depth + 1);
        _t.Set("squares", _squares.Count);
        _t.Set("depth", _deepest);
    }

    // -- range search -----------------------------------------------------------------

    /// <summary>Every point inside the rectangle x_lo, y_lo, x_hi, y_hi, edges included.</summary>
    public List<int> Search(int[] box)
    {
        var found = new List<int>();
        _looked = 0;
        Search(_root, box, found);
        return found;
    }

    private void Search(Square square, int[] box, List<int> found)
    {
        int xLo = box[0], yLo = box[1], xHi = box[2], yHi = box[3];
        bool overlaps = square.X <= xHi && xLo < square.X + square.Size
            && square.Y <= yHi && yLo < square.Y + square.Size;
        if (!overlaps)
        {
            // Nothing in this square can be in the rectangle: skip it and everything under it.
            Draw(square, "rejected");
            var skipped = new List<int>();
            Collect(square, skipped);
            if (skipped.Count > 0)
            {
                _plane.MarkAll(skipped, "rejected");
            }
            return;
        }
        Draw(square, "active");
        foreach (int p in square.Points)
        {
            _looked++;
            _t.Set("points tested", _looked);
            if (xLo <= _xs[p] && _xs[p] <= xHi && yLo <= _ys[p] && _ys[p] <= yHi)
            {
                found.Add(p);
                _plane.Mark(p, "path");
                _t.Set("found", found.Count);
            }
            else
            {
                _plane.Mark(p, "visited");
            }
        }
        foreach (Square child in square.Children)
        {
            Search(child, box, found);
        }
    }

    /// <summary>The points in a square, untraced.</summary>
    private static void Collect(Square square, List<int> output)
    {
        output.AddRange(square.Points);
        foreach (Square child in square.Children)
        {
            Collect(child, output);
        }
    }

    public static void Run(JsonElement input, Tracer t)
    {
        int size = input.GetProperty("size").GetInt32();
        TracedPlane plane = t.Plane("plane", JsonSerializer.SerializeToElement(new { x_min = 0, x_max = size, y_min = 0, y_max = size }));
        var xs = new List<int>();
        var ys = new List<int>();
        foreach (JsonElement point in input.GetProperty("points").EnumerateArray())
        {
            xs.Add(point[0].GetInt32());
            ys.Add(point[1].GetInt32());
        }
        int capacity = input.GetProperty("capacity").GetInt32();
        t.Set("capacity", capacity);
        var tree = new Quadtree(t, plane, xs, ys, size, capacity);
        var points = new List<int>();
        for (int i = 0; i < xs.Count; i++)
        {
            int p = plane.Add(xs[i], ys[i], Name(i));
            points.Add(p);
            tree.Insert(p);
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
