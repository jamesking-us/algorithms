// Horner's method: evaluate a polynomial with one multiplication and one addition per coefficient.
//
// Written out, 2x³ − 6x² + 2x − 1 is ((2x − 6)x + 2)x − 1: start with the leading coefficient, then
// repeatedly multiply by x and add the next one. The running values are also the coefficients of the
// quotient when the polynomial is divided by (x − c), which is why the same table is called synthetic division.
using System.Text.Json;
using Algoviz;

namespace Topics.Mathematics;

public static class HornersMethod
{
    /// <summary>
    /// Return p(c). coefficients holds the polynomial's coefficients, the highest power first.
    /// Row 0 of the division table receives each running value times c, carried to the next column;
    /// row 1 receives the running values. All but the last of these are the quotient of p(x) / (x − c),
    /// and the last is the remainder, p(c).
    /// </summary>
    public static int Horner(TracedArray coefficients, int c, TracedGrid division, Tracer t)
    {
        int running = 0;
        int multiplications = 0;
        for (int i = 0; i < coefficients.Length; i++)
        {
            coefficients.Pointer("next", i);
            int carried = running * c;
            if (i > 0)
            {
                multiplications++;
                division.Set(0, i, carried);
            }
            running = carried + coefficients.Get(i);
            division.Set(1, i, running);
            coefficients.Mark(i, "done");
            t.Set("value", running);
            t.Set("multiplications", multiplications);
        }
        coefficients.Pointer("next", -1);
        return running;
    }

    /// <summary>x − c as text: "x − 3", or "x + 2" when c is −2.</summary>
    public static string Divisor(int c) => c >= 0 ? $"x − {c}" : $"x + {-c}";

    public static void Run(JsonElement input, Tracer t)
    {
        int[] values = input.GetProperty("coefficients").EnumerateArray().Select(v => v.GetInt32()).ToArray();
        int c = input.GetProperty("x").GetInt32();
        int n = values.Length;
        var powers = new List<string>();
        for (int i = 0; i < n; i++)
        {
            int power = n - 1 - i;
            powers.Add(power == 0 ? "1" : power == 1 ? "x" : $"x^{power}");
        }
        TracedArray coefficients = t.Array("coefficients", values);
        TracedGrid division = t.Table("division", [$"carried × {c}", "running value"], powers);
        t.Set("x", c);
        int result = Horner(coefficients, c, division, t);
        for (int i = 0; i < n - 1; i++)
        {
            division.Mark(1, i, "path");
        }
        division.Mark(1, n - 1, "target");
        if (result == 0)
        {
            t.Note($"p({c}) = 0, so {Divisor(c)} divides p exactly: the other running values are the quotient's coefficients");
        }
        else
        {
            t.Note($"p({c}) = {result}. It is also the remainder when p is divided by {Divisor(c)}; the other running values are the quotient");
        }
    }
}
