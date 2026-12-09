// Fast Fourier transform: multiply two polynomials by turning each into its values at the n-th roots of 1,
// multiplying value by value, and turning the products back into coefficients.
using System.Text.Json;
using Algoviz;

namespace Topics.Mathematics;

public static class FastFourierTransform
{
    /// <summary>Complex numbers, kept as real and imaginary parts and drawn as points of the complex plane.</summary>
    public sealed class Values
    {
        public readonly string Name;
        public readonly List<double> Re = [];
        public readonly List<double> Im = [];
        public readonly TracedPlane Plane;

        public Values(string name, int extent, Tracer t)
        {
            Name = name;
            Plane = t.Plane(name, JsonSerializer.SerializeToElement(new
            {
                x_min = -extent, x_max = extent, y_min = -extent, y_max = extent, x_label = "real", y_label = "imaginary",
            }));
        }

        public void Add(double x, double y)
        {
            Re.Add(x);
            Im.Add(y);
            Plane.Add(x, y, Name + (Re.Count - 1));
        }

        public int Size => Re.Count;

        public void Set(int k, double x, double y)
        {
            Re[k] = x;
            Im[k] = y;
            Plane.Move(k, x, y);
        }

        public void Swap(int i, int j)
        {
            double x = Re[i];
            double y = Im[i];
            Set(i, Re[j], Im[j]);
            Set(j, x, y);
        }
    }

    /// <summary>No value of the polynomial on the unit circle is larger than the sum of its coefficients' sizes.</summary>
    public static int SizeBound(List<int> coefficients) => coefficients.Sum(Math.Abs);

    /// <summary>Half the width of a plane that holds values up to the bound, with a margin.</summary>
    public static int Extent(int bound) => bound + bound / 4 + 1;

    /// <summary>A polynomial's coefficients, lowest power first, padded with zeros to n.</summary>
    public static Values Coefficients(string name, List<int> given, int n, Tracer t)
    {
        Values values = new(name, Extent(SizeBound(given)), t);
        for (int k = 0; k < n; k++)
        {
            values.Add(k < given.Count ? given[k] : 0.0, 0.0);
        }
        return values;
    }

    /// <summary>Move every element to the index whose binary digits are those of its own index, reversed.</summary>
    public static void Reorder(Values values)
    {
        int n = values.Size;
        int j = 0; // i with its bits reversed: counts upwards from the high bit instead of the low one
        for (int i = 1; i < n; i++)
        {
            int bit = n / 2;
            while (j >= bit) // this bit of j is 1: clear it and carry into the next lower bit
            {
                j -= bit;
                bit /= 2;
            }
            j += bit;
            if (i < j) values.Swap(i, j);
        }
    }

    /// <summary>The butterfly network: a column of n nodes before the first stage and after each one, and its wires.</summary>
    public static JsonElement NetworkDrawing(int n)
    {
        int stages = 0;
        while ((1 << stages) < n) stages++;
        List<object> nodes = [];
        for (int stage = 0; stage <= stages; stage++)
        {
            for (int row = 0; row < n; row++)
            {
                double x = stages == 0 ? 0.5 : 0.08 + 0.84 * stage / stages;
                double y = n == 1 ? 0.5 : 0.1 + 0.8 * row / (n - 1);
                nodes.Add(new { label = row.ToString(), x, y });
            }
        }
        List<int[]> edges = [];
        int half = 1;
        for (int stage = 0; stage < stages; stage++)
        {
            for (int row = 0; row < n; row++)
            {
                int partner = row ^ half; // the other end of its butterfly
                edges.Add([stage * n + row, (stage + 1) * n + row]);
                edges.Add([stage * n + partner, (stage + 1) * n + row]);
            }
            half *= 2;
        }
        return JsonSerializer.SerializeToElement(new { directed = true, nodes, edges });
    }

    /// <summary>
    /// Replace a polynomial's n coefficients by its values at the n-th roots of 1, in place. n must be a power of two.
    /// Entry k ends up holding the value at w^k, where w = cos(2π/n) + i·sin(2π/n). With invert, w turns the
    /// other way and every butterfly halves its results: that turns values back into coefficients.
    /// </summary>
    public static void Transform(Values values, bool invert, Tracer t, TracedGraph? network = null)
    {
        int n = values.Size;
        Reorder(values);
        int stage = 0;
        for (int size = 2; size <= n; size *= 2)
        {
            int half = size / 2;
            for (int k = 0; k < half; k++)
            {
                // The k-th power of the size-th root of 1: k/size of a full turn round the unit circle.
                double angle = 2.0 * Fmath.Pi * k / size;
                if (invert) angle = -angle;
                double wr = Fmath.Cos(angle);
                double wi = Fmath.Sin(angle);
                t.Set("w", $"e^({(invert ? "-" : "")}2πi·{k}/{size})");
                for (int start = 0; start < n; start += size)
                {
                    int i = start + k;
                    int j = i + half;
                    values.Plane.Pair(i, j);
                    // i holds the value of the even-indexed half, j that of the odd-indexed half.
                    double ur = values.Re[i];
                    double ui = values.Im[i];
                    double vr = values.Re[j] * wr - values.Im[j] * wi; // w times the value at j
                    double vi = values.Re[j] * wi + values.Im[j] * wr;
                    if (invert)
                    {
                        values.Set(i, (ur + vr) * 0.5, (ui + vi) * 0.5);
                        values.Set(j, (ur - vr) * 0.5, (ui - vi) * 0.5);
                    }
                    else
                    {
                        values.Set(i, ur + vr, ui + vi);
                        values.Set(j, ur - vr, ui - vi);
                    }
                    if (network != null)
                    {
                        foreach (int row in new[] { i, j })
                        {
                            network.MarkEdge(stage * n + i, (stage + 1) * n + row, "tree");
                            network.MarkEdge(stage * n + j, (stage + 1) * n + row, "tree");
                        }
                    }
                }
            }
            stage++;
        }
        t.Set("w", null);
    }

    /// <summary>Return the coefficients of the product of two polynomials, each given lowest power first.</summary>
    public static TracedArray Multiply(List<int> first, List<int> second, Tracer t)
    {
        int length = first.Count + second.Count - 1;
        int n = 1;
        while (n < length) n *= 2;
        Values a = Coefficients("a", first, n, t);
        Values b = Coefficients("b", second, n, t);
        t.Note($"The product has {length} coefficients, so both are padded with zeros to {n}, a power of two");

        t.Note("Transform a: reorder by reversed binary index, then combine pairs, stage by stage");
        Transform(a, false, t);
        t.Note("Transform b in the same way");
        Transform(b, false, t);

        t.Note("Multiply value by value: these are the values of the product at the same points");
        Values c = new("c", Extent(SizeBound(first) * SizeBound(second)), t); // no value of the product is larger
        for (int k = 0; k < n; k++)
        {
            c.Add(a.Re[k] * b.Re[k] - a.Im[k] * b.Im[k], a.Re[k] * b.Im[k] + a.Im[k] * b.Re[k]);
        }

        t.Note("Transform c back: w turns the other way, and every butterfly halves, which divides by n in the end");
        Transform(c, true, t);
        t.Note("Every value now lies on the real axis, up to rounding error: round each to a whole number");
        TracedArray product = t.Array("product", new int[length]);
        for (int k = 0; k < length; k++)
        {
            product.Set(k, (int)Math.Floor(c.Re[k] + 0.5));
        }
        return product;
    }

    /// <summary>The decimal digits of x, the units first.</summary>
    public static List<int> Digits(int x)
    {
        List<int> result = [x % 10];
        x /= 10;
        while (x > 0)
        {
            result.Add(x % 10);
            x /= 10;
        }
        return result;
    }

    /// <summary>Return x times y, multiplying their digits as the coefficients of two polynomials in 10.</summary>
    public static long MultiplyNumbers(int x, int y, Tracer t)
    {
        List<int> first = Digits(x);
        first.Add(0); // one more digit, a zero, so that the last carry has a place to go
        TracedArray product = Multiply(first, Digits(y), t);
        t.Note("Each coefficient is a sum of digit products. Carry the tens upwards to get the digits");
        int carry = 0;
        for (int i = 0; i < product.Length; i++)
        {
            int total = product.Get(i) + carry;
            product.Set(i, total % 10);
            carry = total / 10;
            t.Set("carry", carry);
        }
        long result = 0;
        for (int i = product.Length - 1; i >= 0; i--)
        {
            result = result * 10 + product.Peek(i);
        }
        t.Set("product", result);
        return result;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        if (input.TryGetProperty("x", out JsonElement x))
        {
            MultiplyNumbers(x.GetInt32(), input.GetProperty("y").GetInt32(), t);
        }
        else if (input.TryGetProperty("values", out JsonElement given))
        {
            List<int> coefficients = Ints(given);
            int n = coefficients.Count;
            Values values = Coefficients("a", coefficients, n, t);
            TracedGraph network = t.Graph("network", NetworkDrawing(n));
            t.Note("Each column of the network is the array after one more stage; each pair of crossing wires is a butterfly");
            Transform(values, false, t, network);
            t.Note($"Entry k now holds the value of the polynomial at the k-th of the {n} roots of 1");
        }
        else
        {
            Multiply(Ints(input.GetProperty("a")), Ints(input.GetProperty("b")), t);
        }
    }

    private static List<int> Ints(JsonElement values) => values.EnumerateArray().Select(v => v.GetInt32()).ToList();
}
