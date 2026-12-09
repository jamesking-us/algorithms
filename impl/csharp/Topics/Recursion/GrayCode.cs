// Gray code: list every n-bit code so that neighbours differ in one bit, by reflecting and prefixing.
using System.Text.Json;
using Algoviz;

namespace Topics.Recursion;

public static class GrayCode
{
    /// <summary>
    /// Fill the first 2^bits rows of the last <paramref name="bits"/> columns with the Gray code of that many bits.
    ///
    /// The code for bits is the code for bits - 1 with a 0 in front, followed by the same code
    /// in reverse order with a 1 in front.
    /// </summary>
    public static void ReflectAndPrefix(TracedGrid codes, Tracer t, int bits)
    {
        t.Enter("gray", [("bits", bits)]);
        if (bits > 0)
        {
            ReflectAndPrefix(codes, t, bits - 1);
            int n = codes.Cols - 2; // the last two columns hold numbers, not bits
            int half = 1 << (bits - 1);
            int low = n - bits + 1; // the columns already filled, low..n-1
            for (int r = half; r < 2 * half; r++)
            {
                // Reflect: row r is a copy of the row the same distance above the middle line.
                int mirror = 2 * half - 1 - r;
                for (int c = low; c < n; c++)
                {
                    int bit = codes.Get(mirror, c);
                    codes.Set(r, c, bit);
                }
            }
            for (int r = 0; r < 2 * half; r++)
            {
                codes.Set(r, n - bits, r < half ? 0 : 1); // prefix: 0 on the old half, 1 on the mirror
            }
        }
        t.Exit();
    }

    /// <summary>Read each row as a number, compare it with i XOR (i >> 1), and mark the one bit that changed.</summary>
    public static void CheckWithFormula(TracedGrid codes)
    {
        int n = codes.Cols - 2;
        int previous = 0; // the code in the row above
        for (int i = 0; i < codes.Rows; i++)
        {
            int value = 0;
            for (int c = 0; c < n; c++)
            {
                int bit = codes.Get(i, c);
                value = 2 * value + bit;
            }
            codes.Set(i, n, value);
            codes.Set(i, n + 1, i ^ (i >> 1));
            if (i > 0)
            {
                int changed = value ^ previous; // a single bit: the one that differs from the row above
                int column = n - 1;
                while (changed > 1)
                {
                    changed >>= 1;
                    column--;
                }
                codes.Mark(i, column, "path");
            }
            previous = value;
        }
    }

    public static void Run(JsonElement input, Tracer t)
    {
        int n = input.GetProperty("bits").GetInt32();
        var rows = new List<string>();
        for (int i = 0; i < 1 << n; i++)
        {
            rows.Add(i.ToString());
        }
        var cols = new List<string>();
        for (int c = 0; c < n; c++)
        {
            cols.Add("b" + (n - 1 - c));
        }
        cols.Add("code"); // the code read as a number
        cols.Add("xor"); // and i XOR (i >> 1)
        TracedGrid codes = t.Table("codes", rows, cols);
        t.Legend("path", "The bit that changed");
        ReflectAndPrefix(codes, t, n);
        CheckWithFormula(codes);
    }
}
