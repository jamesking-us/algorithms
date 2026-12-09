// Karatsuba multiplication: multiply two long numbers with three half-length products instead of four.
using System.Text.Json;
using Algoviz;

namespace Topics.Recursion;

/// <summary>One multiplication, drawn as the tree of the calls it makes.</summary>
public sealed class KaratsubaMultiplication(Tracer t)
{
    private readonly TracedNodes _calls = t.Nodes("calls", "tree");

    /// <summary>How many products of two single digits have been needed.</summary>
    public int Multiplications { get; private set; }

    /// <summary>How many decimal digits x has. Zero has one.</summary>
    public static int Digits(long x)
    {
        int count = 1;
        while (x >= 10)
        {
            x /= 10;
            count++;
        }
        return count;
    }

    /// <summary>Ten to the power <paramref name="exponent"/>.</summary>
    private static long PowerOfTen(int exponent)
    {
        long power = 1;
        for (int k = 0; k < exponent; k++)
        {
            power *= 10;
        }
        return power;
    }

    /// <summary>x with a bar before its last <paramref name="half"/> digits: 1234 with half 2 is 12|34.</summary>
    private static string SplitText(long x, int half) =>
        x / PowerOfTen(half) + "|" + (x % PowerOfTen(half)).ToString().PadLeft(half, '0');

    /// <summary>
    /// Return x times y. Neither may be negative, and both must be below 10^8.
    /// The call hangs its node under <paramref name="parent"/>, as child number <paramref name="part"/>.
    /// </summary>
    public long Multiply(long x, long y, TracedNode? parent = null, string part = "")
    {
        if (x == 0 || y == 0)
        {
            return 0; // nothing to multiply, so nothing is drawn
        }
        t.Enter("multiply", [("x", x), ("y", y)]);
        int size = Math.Max(Digits(x), Digits(y));
        TracedNode node;
        long product;
        if (size == 1)
        {
            node = _calls.Create(1, $"{x}×{y}");
            parent?.SetChild(part, node);
            product = x * y; // the base case: one multiplication of two digits
            Multiplications++;
            node.Note(product.ToString());
            node.Mark("done");
            t.Set("multiplications", Multiplications);
            t.Exit();
            return product;
        }

        node = _calls.Create(size);
        parent?.SetChild(part, node);
        int half = size / 2;
        long scale = PowerOfTen(half);
        long a = x / scale, b = x % scale; // x = a·scale + b
        long c = y / scale, d = y % scale; // y = c·scale + d
        node.Note(SplitText(x, half) + " × " + SplitText(y, half));
        node.Mark("active");
        long high = Multiply(a, c, node, "1");
        long low = Multiply(b, d, node, "2");
        // (a - b)(c - d) = ac - ad - bc + bd, so one more product gives the middle: ad + bc = ac + bd - (a - b)(c - d).
        long cross = Multiply(Math.Abs(a - b), Math.Abs(c - d), node, "3");
        if ((a < b) != (c < d))
        {
            cross = -cross; // the two differences have opposite signs
        }
        long middle = high + low - cross;
        product = high * scale * scale + middle * scale + low;
        string sign = cross >= 0 ? "−" : "+";
        t.Note($"{x} × {y} = {high} × {scale * scale} + ({high} + {low} {sign} {Math.Abs(cross)}) × {scale} + {low}");
        node.Note(product.ToString());
        node.Mark("done");
        t.Exit();
        return product;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        long x = input.GetProperty("x").GetInt64();
        long y = input.GetProperty("y").GetInt64();
        t.Set("schoolbook multiplications", Digits(x) * Digits(y));
        long product = new KaratsubaMultiplication(t).Multiply(x, y);
        t.Set("product", product.ToString());
    }
}
