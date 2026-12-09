// Pollard's rho: find a factor of n by following x → x² + c (mod n) at two speeds until the gap between them shares a factor with n.
using System.Text.Json;
using Algoviz;

namespace Topics.Mathematics;

public static class PollardRho
{
    private const int X = 0, Y = 1, Gap = 2, Gcd = 3, XMod = 4, YMod = 5; // the columns of each attempt's table
    private const int MostAttempts = 20;

    public static int GreatestCommonDivisor(int a, int b)
    {
        while (b != 0)
        {
            (a, b) = (b, a % b);
        }
        return a;
    }

    /// <summary>The next number in the sequence. n is below 2^31, so x·x is below 2^62.</summary>
    public static int Step(int x, int c, int n) => (int)(((long)x * x + c) % n);

    /// <summary>How many steps the attempt with this c takes, so that its table has a row for each.</summary>
    public static int CountSteps(int n, int c, int start)
    {
        int x = start, y = start;
        int d = 1;
        int steps = 0;
        while (d == 1)
        {
            x = Step(x, c, n);
            y = Step(Step(y, c, n), c, n);
            d = GreatestCommonDivisor(Math.Abs(x - y), n);
            steps++;
        }
        return steps;
    }

    /// <summary>Run one attempt: return a factor of n found by Floyd's cycle detection, or n itself if the attempt fails.</summary>
    public static int Attempt(int n, int c, int start, Tracer t)
    {
        int rows = CountSteps(n, c, start) + 1;
        TracedGrid table = t.Table($"c = {c}", Enumerable.Range(0, rows).Select(i => i.ToString()).ToList(),
            ["x", "y", "|x − y|", "gcd", "x mod p", "y mod p"]);
        int x = start, y = start; // the tortoise x moves one step at a time, the hare y two
        table.Set(0, X, x);
        table.Set(0, Y, y);
        int d = 1;
        int i = 0;
        while (d == 1)
        {
            x = Step(x, c, n);
            y = Step(Step(y, c, n), c, n);
            i++;
            table.Set(i, X, x);
            table.Set(i, Y, y);
            int gap = Math.Abs(x - y);
            table.Set(i, Gap, gap);
            // Modulo an unknown prime factor p the sequence repeats long before it does modulo n. Once x and y
            // have met modulo p, p divides their gap, and the greatest common divisor gives it away.
            d = GreatestCommonDivisor(gap, n);
            table.Set(i, Gcd, d);
        }
        if (d == n)
        {
            table.Mark(i, Gcd, "rejected");
            t.Note($"x and y met modulo n itself, so the gcd is {n}: no factor this time. Try again with c = {c + 1}");
            return d;
        }
        table.Mark(i, Gcd, "path");
        t.Note($"{d} divides {n}. Modulo {d}, the two sequences had already met while x and y were still different");
        for (int row = 0; row < rows; row++)
        {
            table.Set(row, XMod, table.Value(row, X) % d);
            table.Set(row, YMod, table.Value(row, Y) % d);
        }
        table.Mark(i, XMod, "path");
        table.Mark(i, YMod, "path");
        return d;
    }

    /// <summary>Return a factor of n other than 1 and n, or n if every attempt fails. n must be odd, composite and below 2^31.</summary>
    public static int Factor(int n, int start, Tracer t)
    {
        for (int c = 1; c <= MostAttempts; c++)
        {
            t.Set("c", c);
            int d = Attempt(n, c, start, t);
            if (d != n)
            {
                t.Note($"{n} = {d} × {n / d}");
                return d;
            }
        }
        return n;
    }

    public static void Run(JsonElement input, Tracer t) =>
        Factor(input.GetProperty("n").GetInt32(), input.GetProperty("start").GetInt32(), t);
}
