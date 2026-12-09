// Strassen multiplication: multiply two matrices with seven half-size products instead of eight.
using System.Text.Json;
using Algoviz;

namespace Topics.Recursion;

/// <summary>One multiplication, drawn as the tree of the calls it makes.</summary>
public sealed class StrassenMultiplication(Tracer t)
{
    /// <summary>The seven products, written with the quarters of the two matrices a call is given.</summary>
    private static readonly string[] Products =
    [
        "(A11 + A22) × (B11 + B22)",
        "(A21 + A22) × B11",
        "A11 × (B12 − B22)",
        "A22 × (B21 − B11)",
        "(A11 + A12) × B22",
        "(A21 − A11) × (B11 + B12)",
        "(A12 − A22) × (B21 + B22)",
    ];

    /// <summary>The quarters of the result, in reading order: C11, C12, C21, C22.</summary>
    private static readonly string[] Quarters = ["M1 + M4 − M5 + M7", "M3 + M5", "M2 + M4", "M1 − M2 + M3 + M6"];

    private readonly TracedNodes _calls = t.Nodes("calls", "tree");
    private int _multiplications; // how many products of two numbers have been needed
    private bool _explained; // whether the note about undrawn products has been given

    private static int[][] Add(int[][] x, int[][] y) =>
        x.Select((row, r) => row.Select((value, c) => value + y[r][c]).ToArray()).ToArray();

    private static int[][] Subtract(int[][] x, int[][] y) =>
        x.Select((row, r) => row.Select((value, c) => value - y[r][c]).ToArray()).ToArray();

    /// <summary>The quarter of x whose first cell is (top, left).</summary>
    private static int[][] Quarter(int[][] x, int top, int left)
    {
        int half = x.Length / 2;
        return x.Skip(top).Take(half).Select(row => row.Skip(left).Take(half).ToArray()).ToArray();
    }

    /// <summary>Put four quarters back together.</summary>
    private static int[][] Join(int[][] c11, int[][] c12, int[][] c21, int[][] c22) =>
        c11.Select((row, r) => row.Concat(c12[r]).ToArray())
            .Concat(c21.Select((row, r) => row.Concat(c22[r]).ToArray()))
            .ToArray();

    /// <summary>
    /// Return a times b. Both are n by n, and n is a power of two.
    /// <paramref name="node"/> is this call's node in the tree, or null if the call is not drawn.
    /// </summary>
    public int[][] Multiply(int[][] a, int[][] b, TracedNode? node)
    {
        int n = a.Length;
        if (n == 1)
        {
            _multiplications++;
            return [[a[0][0] * b[0][0]]]; // the base case: one multiplication of two numbers
        }
        int half = n / 2;
        int[][] a11 = Quarter(a, 0, 0), a12 = Quarter(a, 0, half), a21 = Quarter(a, half, 0), a22 = Quarter(a, half, half);
        int[][] b11 = Quarter(b, 0, 0), b12 = Quarter(b, 0, half), b21 = Quarter(b, half, 0), b22 = Quarter(b, half, half);
        int[][] m1 = Product(1, Add(a11, a22), Add(b11, b22), node);
        int[][] m2 = Product(2, Add(a21, a22), b11, node);
        int[][] m3 = Product(3, a11, Subtract(b12, b22), node);
        int[][] m4 = Product(4, a22, Subtract(b21, b11), node);
        int[][] m5 = Product(5, Add(a11, a12), b22, node);
        int[][] m6 = Product(6, Subtract(a21, a11), Add(b11, b12), node);
        int[][] m7 = Product(7, Subtract(a12, a22), Add(b21, b22), node);
        int[][] c11 = Add(Subtract(Add(m1, m4), m5), m7);
        int[][] c12 = Add(m3, m5);
        int[][] c21 = Add(m2, m4);
        int[][] c22 = Add(Add(Subtract(m1, m2), m3), m6);
        return Join(c11, c12, c21, c22);
    }

    /// <summary>
    /// Return x times y, which is product M<paramref name="number"/> of the call drawn at <paramref name="parent"/>.
    /// The first product of a drawn call is drawn in full. Each of the other six is a single
    /// node: it is computed in the same way, without drawing the calls below it.
    /// </summary>
    private int[][] Product(int number, int[][] x, int[][] y, TracedNode? parent)
    {
        if (parent is null)
        {
            return Multiply(x, y, null);
        }
        t.Set($"M{number}", Products[number - 1]);
        TracedNode node = _calls.Create(x.Length, $"M{number}");
        parent.SetChild(number.ToString(), node);
        return Call(node, x, y, number == 1);
    }

    /// <summary>
    /// Run the call drawn at <paramref name="node"/> and return x times y. Its own seven products are
    /// drawn only if <paramref name="inFull"/>.
    /// </summary>
    private int[][] Call(TracedNode node, int[][] x, int[][] y, bool inFull)
    {
        int n = x.Length;
        if (n == 1)
        {
            t.Enter("multiply", [("a", x[0][0]), ("b", y[0][0])]);
        }
        else
        {
            t.Enter("multiply", [("n", n)]);
            if (!inFull && !_explained)
            {
                _explained = true;
                t.Note("From here on a product of two matrices is a single node. It makes seven products "
                    + "of its own in the same way, and only the count of multiplications shows them");
            }
        }
        node.Mark("active");
        int[][] result = Multiply(x, y, inFull ? node : null);
        if (n == 1)
        {
            node.Note(result[0][0].ToString());
        }
        node.Mark("done");
        if (n == 1 || !inFull)
        {
            t.Set("multiplications", _multiplications); // otherwise the calls below have shown it already
        }
        t.Exit();
        return result;
    }

    /// <summary>The numbers of a table in the standard input shape.</summary>
    private static int[][] ValuesOf(JsonElement table) =>
        table.GetProperty("values").EnumerateArray()
            .Select(row => row.EnumerateArray().Select(value => value.GetInt32()).ToArray())
            .ToArray();

    /// <summary>
    /// Return the product of two n by n matrices of integers, where n is a power of two.
    /// <paramref name="a"/> and <paramref name="b"/> are tables in the standard input shape: <c>values</c> and
    /// the labels of the rows and columns.
    /// </summary>
    public static int[][] Strassen(JsonElement a, JsonElement b, Tracer t)
    {
        int[][] aValues = ValuesOf(a), bValues = ValuesOf(b);
        int n = aValues.Length;
        string[] labels = Enumerable.Range(1, n).Select(k => k.ToString()).ToArray();
        t.Grid("A", a);
        t.Grid("B", b);
        TracedGrid c = t.Table("C", labels, labels);
        t.Set("schoolbook multiplications", n * n * n);

        var work = new StrassenMultiplication(t);
        TracedNode root = work._calls.Create(n, "A×B");
        int[][] product = work.Call(root, aValues, bValues, true);

        if (n == 1)
        {
            c.Set(0, 0, product[0][0]);
            return product;
        }
        int half = n / 2;
        for (int k = 0; k < 4; k++)
        {
            int top = half * (k / 2), left = half * (k % 2);
            t.Set($"C{k / 2 + 1}{k % 2 + 1}", Quarters[k]);
            for (int r = top; r < top + half; r++)
            {
                for (int col = left; col < left + half; col++)
                {
                    c.Set(r, col, product[r][col]);
                }
            }
        }
        return product;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        Strassen(input.GetProperty("a"), input.GetProperty("b"), t);
    }
}
