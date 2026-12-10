// Continued fractions: write x as a0 + 1/(a1 + 1/(a2 + ...)), and cut the expansion short for the best
// rational approximations of x.
//
// Each term is the whole part of what is left, and the next step expands one over the fractional part.
// For a fraction this is Euclid's algorithm. For (P + √D)/Q it stays exact in whole numbers, because
// one over such a number is again of that form. The convergents p/q, the expansion cut after each term,
// come from p_k = a_k·p_(k−1) + p_(k−2), and likewise for q, and they close in on x from alternate sides.
using System.Text.Json;
using Algoviz;

namespace Topics.Mathematics;

public static class ContinuedFractions
{
    // The columns of the table.
    private const int Top = 0, Bottom = 1, A = 2, P = 3, Q = 4, Value = 5, Error = 6;

    /// <summary>
    /// The square root by Newton's iteration.
    /// Written out, with a fixed number of steps, so that all four languages of this site compute
    /// exactly the same digits. In your own code, call the library's sqrt.
    /// </summary>
    public static double SquareRoot(double value)
    {
        if (value <= 0.0)
        {
            return 0.0;
        }
        double root = (value + 1.0) / 2.0; // never below the true root
        for (int step = 0; step < 60; step++)
        {
            root = (root + value / root) / 2.0;
        }
        return root;
    }

    /// <summary>The largest whole number whose square is at most n.</summary>
    public static int WholeRoot(int n)
    {
        int s = 0;
        while ((long)(s + 1) * (s + 1) <= n)
        {
            s++;
        }
        return s;
    }

    /// <summary>Record term a in row k, and the convergent it completes: p_k = a·p_(k−1) + p_(k−2), likewise q.</summary>
    private static void AddConvergent(TracedGrid table, TracedPlot chart, int k, int a, List<(long P, long Q)> convergents,
        double x)
    {
        var (pBefore, qBefore) = convergents[^1];
        var (pTwo, qTwo) = convergents[^2];
        long p = a * pBefore + pTwo;
        long q = a * qBefore + qTwo;
        convergents.Add((p, q));
        table.Set(k, A, a);
        table.Set(k, P, (int)p);
        table.Set(k, Q, (int)q);
        double value = (double)p / (double)q;
        table.SetReal(k, Value, value);
        chart.Add("p/q", k, value);
        table.SetReal(k, Error, value - x); // the sign alternates: below x, above, below, ...
        if (value == x)
        {
            table.Mark(k, Value, "path");
        }
    }

    /// <summary>Return the terms of numerator/denominator (both positive): Euclid's algorithm, keeping the quotients.</summary>
    public static List<int> ExpandFraction(int numerator, int denominator, TracedGrid table, TracedPlot chart, Tracer t)
    {
        double x = (double)numerator / (double)denominator;
        var convergents = new List<(long P, long Q)> { (0, 1), (1, 0) }; // p_(−2)/q_(−2) and p_(−1)/q_(−1), which start the recurrence
        var terms = new List<int>();
        int top = numerator;
        int bottom = denominator;
        int k = 0;
        while (bottom != 0)
        {
            table.Set(k, Top, top);
            table.Set(k, Bottom, bottom);
            int a = top / bottom; // the whole part of top/bottom
            terms.Add(a);
            AddConvergent(table, chart, k, a, convergents, x);
            (top, bottom) = (bottom, top - a * bottom); // one over the fractional part: bottom/(top mod bottom)
            k++;
        }
        t.Note($"The remainder is 0 after {k} terms: a fraction has a finite expansion, and its last convergent is the fraction in lowest terms");
        return terms;
    }

    /// <summary>
    /// Return the first count terms of (p0 + √d)/q0.
    /// d is not a perfect square, q0 > 0 divides d − p0², and the number is √d itself (p0 = 0, q0 = 1) or
    /// reduced (above 1, with its conjugate (p0 − √d)/q0 between −1 and 0). Then every P and Q stays positive.
    /// </summary>
    public static List<int> ExpandQuadratic(int p0, int d, int q0, int count, TracedGrid table, TracedPlot chart, Tracer t)
    {
        double x = (p0 + SquareRoot(d)) / q0;
        int s = WholeRoot(d);
        var convergents = new List<(long P, long Q)> { (0, 1), (1, 0) };
        var terms = new List<int>();
        int p = p0;
        int q = q0;
        for (int k = 0; k < count; k++)
        {
            table.Set(k, Top, p);
            table.Set(k, Bottom, q);
            int a = (p + s) / q; // the whole part of (p + √d)/q, since √d lies between s and s + 1
            terms.Add(a);
            AddConvergent(table, chart, k, a, convergents, x);
            // (p + √d)/q − a = (√d − (a·q − p))/q, and one over it is (a·q − p + √d) / ((d − (a·q − p)²)/q).
            p = a * q - p;
            q = (d - p * p) / q;
        }
        t.Note("The terms of a quadratic irrational repeat for ever: Lagrange's theorem");
        return terms;
    }

    /// <summary>How many terms a fraction has, so that the table has a row for each.</summary>
    public static int CountTerms(int numerator, int denominator)
    {
        int count = 0;
        while (denominator != 0)
        {
            (numerator, denominator) = (denominator, numerator % denominator);
            count++;
        }
        return count;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("path", "Exactly x");
        TracedPlot chart = t.Plot("convergents", ["p/q", "x"], "k", "value");
        bool fraction = input.TryGetProperty("numerator", out JsonElement numerator);
        double x;
        int rows;
        string top;
        string bottom;
        if (fraction)
        {
            int denominator = input.GetProperty("denominator").GetInt32();
            x = (double)numerator.GetInt32() / (double)denominator;
            rows = CountTerms(numerator.GetInt32(), denominator);
            top = "dividend";
            bottom = "divisor";
        }
        else
        {
            x = (input.GetProperty("P").GetInt32() + SquareRoot(input.GetProperty("D").GetInt32())) / input.GetProperty("Q").GetInt32();
            rows = input.GetProperty("terms").GetInt32();
            top = "P";
            bottom = "Q";
        }
        t.Set("x", x);
        chart.Add("x", 0, x);
        chart.Add("x", rows - 1, x);
        string[] labels = Enumerable.Range(0, rows).Select(k => $"{k}").ToArray();
        TracedGrid table = t.Table("expansion", labels, [top, bottom, "a", "p", "q", "p/q", "p/q - x"]);
        if (fraction)
        {
            ExpandFraction(numerator.GetInt32(), input.GetProperty("denominator").GetInt32(), table, chart, t);
        }
        else
        {
            ExpandQuadratic(input.GetProperty("P").GetInt32(), input.GetProperty("D").GetInt32(), input.GetProperty("Q").GetInt32(),
                rows, table, chart, t);
        }
    }
}
