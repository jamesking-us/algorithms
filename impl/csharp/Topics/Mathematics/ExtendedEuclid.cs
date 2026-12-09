// Extended Euclid: the greatest common divisor of a and b, and whole numbers x and y with a·x + b·y equal to it.
using System.Text.Json;
using Algoviz;

namespace Topics.Mathematics;

public static class ExtendedEuclid
{
    private const int Q = 0, R = 1, X = 2, Y = 3; // the columns of the table

    /// <summary>
    /// Return (g, x, y) where g is the greatest common divisor of a and b, and a·x + b·y = g.
    /// Neither number may be negative, and both must be below 2^30.
    /// </summary>
    public static (int G, int X, int Y) ExtendedGcd(int a, int b, Tracer t)
    {
        int rows = CountDivisions(a, b) + 2;
        TracedGrid table = t.Table("table", Enumerable.Range(0, rows).Select(k => k.ToString()).ToList(),
            ["q", "r", "x", "y"]);
        // Every row keeps r = a·x + b·y true. The first two rows say so for a and b themselves.
        (int oldR, int oldX, int oldY) = (a, 1, 0);
        table.Set(0, R, oldR);
        table.Set(0, X, oldX);
        table.Set(0, Y, oldY);
        (int r, int x, int y) = (b, 0, 1);
        table.Set(1, R, r);
        table.Set(1, X, x);
        table.Set(1, Y, y);

        int i = 1; // the row that holds r, x and y
        while (r != 0)
        {
            int q = oldR / r;
            // The next row is the row before, minus q times this row. The equation stays true.
            (oldR, r) = (r, oldR - q * r);
            (oldX, x) = (x, oldX - q * x);
            (oldY, y) = (y, oldY - q * y);
            i++;
            table.Set(i, Q, q);
            table.Set(i, R, r);
            table.Set(i, X, x);
            table.Set(i, Y, y);
        }

        // The last row whose remainder is not zero holds the answer.
        table.Mark(i - 1, R, "path");
        table.Mark(i - 1, X, "path");
        table.Mark(i - 1, Y, "path");
        t.Note($"{a} × {oldX} + {b} × {oldY} = {oldR}");
        return (oldR, oldX, oldY);
    }

    /// <summary>Return the number below modulus that gives 1 when multiplied by a, modulo modulus, or null if there is none.</summary>
    public static int? ModularInverse(int a, int modulus, Tracer t)
    {
        (int g, _, int y) = ExtendedGcd(modulus, a, t);
        if (g != 1)
        {
            t.Note($"{a} and {modulus} share the factor {g}, so {a} has no inverse modulo {modulus}");
            return null;
        }
        // modulus·x + a·y = 1, and modulo the modulus the first term vanishes: a·y = 1.
        int inverse = (y % modulus + modulus) % modulus; // y may be negative: bring it into the range 0 to modulus - 1
        t.Set("inverse", inverse);
        t.Note($"{a} × {inverse} leaves 1 when divided by {modulus}: {inverse} is the inverse of {a} modulo {modulus}");
        return inverse;
    }

    /// <summary>How many divisions Euclid's algorithm makes for a and b, so that the table has a row for each.</summary>
    public static int CountDivisions(int a, int b)
    {
        int count = 0;
        while (b != 0)
        {
            (a, b) = (b, a % b);
            count++;
        }
        return count;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        int a = input.GetProperty("a").GetInt32();
        if (input.TryGetProperty("modulus", out JsonElement modulus))
        {
            ModularInverse(a, modulus.GetInt32(), t);
        }
        else
        {
            ExtendedGcd(a, input.GetProperty("b").GetInt32(), t);
        }
    }
}
