// Kahan summation: carry the low-order part that each floating-point addition rounds away in a second variable,
// the compensation, and feed it back into the next addition. Compared with adding naively, adding the smallest
// first and adding in pairs, against the exact sum.
//
// The terms are whole numbers, so every sum the doubles produce is a whole number too, and the exact sum is
// computed with 64-bit integers. Doubles hold every whole number up to 2^53 exactly; above it they are 2 apart.
using System.Text.Json;
using Algoviz;

namespace Topics.Mathematics;

public static class KahanSummation
{
    /// <summary>The sum of values[lo..hi), as the sum of its two halves.</summary>
    public static double Pairwise(double[] values, int lo, int hi)
    {
        if (hi - lo == 1)
        {
            return values[lo];
        }
        int mid = (lo + hi) / 2;
        double left = Pairwise(values, lo, mid);
        double right = Pairwise(values, mid, hi);
        return left + right;
    }

    /// <summary>The terms in order of size, smallest first, ties in their original order (insertion sort).</summary>
    public static long[] SmallestFirst(long[] terms)
    {
        long[] order = (long[])terms.Clone();
        for (int i = 1; i < order.Length; i++)
        {
            int k = i;
            while (k > 0 && Math.Abs(order[k - 1]) > Math.Abs(order[k]))
            {
                (order[k - 1], order[k]) = (order[k], order[k - 1]);
                k--;
            }
        }
        return order;
    }

    /// <summary>
    /// Add the terms four ways and return the error of each (naive, smallest first, pairwise and Kahan), and last
    /// the error of the double nearest to the exact sum.
    /// </summary>
    public static long[] Summation(long[] terms, Tracer t)
    {
        int n = terms.Length;
        TracedPlot chart = t.Plot("running error", ["naive", "smallest first", "Kahan", "compensation"], "terms added",
            "computed - exact", steps: ["naive", "smallest first", "Kahan", "compensation"]);
        TracedGrid table = t.Table("results", ["naive", "smallest first", "pairwise", "Kahan", "nearest double"], ["error"]);
        long[] ordered = SmallestFirst(terms);
        long exact = 0; // the true running sum, in 64-bit integers
        long exactSorted = 0;
        double naive = 0.0;
        double sortedSum = 0.0;
        double total = 0.0; // Kahan's running sum
        double c = 0.0; // Kahan's compensation: minus the part of the sum that has been rounded away
        for (int i = 0; i < n; i++)
        {
            double x = terms[i];
            exact += terms[i];
            exactSorted += ordered[i];
            naive = naive + x;
            sortedSum = sortedSum + ordered[i];
            double y = x - c; // the term, corrected by what the last addition lost
            double s = total + y; // big + small: the low bits of y are lost here
            c = (s - total) - y; // (what was really added) - (what we meant to add)
            total = s;
            chart.Add("naive", i + 1, (long)naive - exact);
            chart.Add("smallest first", i + 1, (long)sortedSum - exactSorted);
            chart.Add("Kahan", i + 1, (long)total - exact);
            chart.Add("compensation", i + 1, -(long)c);
        }
        double inPairs = Pairwise(terms.Select(v => (double)v).ToArray(), 0, n);
        long[] results = [(long)naive, (long)sortedSum, (long)inPairs, (long)total];
        long[] errors = new long[5];
        for (int row = 0; row < 4; row++)
        {
            long error = results[row] - exact;
            errors[row] = error;
            table.Set(row, 0, (int)error);
            table.Mark(row, 0, error == 0 ? "done" : "rejected");
        }
        long nearest = (long)(double)exact; // the exact sum rounded once: the best any sum of doubles can return
        table.Set(4, 0, (int)(nearest - exact));
        t.Set("exact sum", exact.ToString());
        errors[4] = nearest - exact;
        return errors;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("done", "Exact");
        t.Legend("rejected", "Off");
        long[] terms = input.GetProperty("terms").EnumerateArray().Select(v => v.GetInt64()).ToArray();
        t.Note($"Add {terms.Length} whole numbers in doubles. Up to 2^53 = 9007199254740992 doubles are 1 apart, above it " +
               "2 apart, and so on: a sum that falls between two doubles is rounded to the nearer one");
        long[] errors = Summation(terms, t);
        t.Set("naive error", errors[0]);
        t.Set("Kahan error", errors[3]);
        t.Note($"Off by: naive {errors[0]}, smallest first {errors[1]}, pairwise {errors[2]}, Kahan {errors[3]}");
        if (errors[4] == 0)
        {
            t.Note("The exact sum is itself a double, so a perfect method would be off by 0");
        }
        else
        {
            t.Note($"The exact sum falls between two doubles: the nearer is off by {errors[4]}, and no method can do better");
        }
        if (errors[3] != errors[4])
        {
            long size = terms.Sum(Math.Abs);
            t.Note($"Kahan's promise is an error of about two roundings of the sum of the sizes of the terms, {size} here, " +
                   "not of the sum itself: when terms cancel, the compensation is rounded away too");
        }
    }
}
