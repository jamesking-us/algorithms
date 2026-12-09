// Segmented sieve: find the primes from low to high one block at a time, crossing out multiples of the primes up to √high.
using System.Text.Json;
using Algoviz;

namespace Topics.Mathematics;

public static class SegmentedSieve
{
    /// <summary>The largest r with r·r <= n, by Newton's method in whole numbers. No floating point, so no rounding error.</summary>
    public static int IntegerSquareRoot(int n)
    {
        if (n < 2)
        {
            return n;
        }
        long x = n;
        long y = (x + 1) / 2;
        while (y < x) // each step comes down towards √n and stops at the first estimate that does not decrease
        {
            x = y;
            y = (x + n / x) / 2;
        }
        return (int)x;
    }

    /// <summary>The numbers first..last in reading order, `width` to a row; 0 and 1, which are not prime, are left blank.</summary>
    public static JsonElement NumberTable(int first, int last, int width)
    {
        var numbers = new List<int?>();
        for (long k = first; k <= last; k++)
        {
            numbers.Add(k >= 2 ? (int)k : null);
        }
        while (numbers.Count % width != 0)
        {
            numbers.Add(null);
        }
        List<int?[]> rows = numbers.Chunk(width).ToList();
        return JsonSerializer.SerializeToElement(new { values = rows });
    }

    /// <summary>The primes up to limit, by the ordinary sieve of Eratosthenes.</summary>
    public static List<int> BasePrimes(int limit, Tracer t)
    {
        int shown = Math.Max(limit, 1); // the table has at least one cell, for 1
        TracedGrid baseTable = t.Grid("base", NumberTable(1, shown, Math.Min(shown, 10)));
        bool[] crossedOut = new bool[limit + 1];
        var primes = new List<int>();
        for (int p = 2; p <= limit; p++)
        {
            if (crossedOut[p])
            {
                continue;
            }
            primes.Add(p);
            baseTable.MarkCell(p - 1, "done");
            for (int multiple = p * p; multiple <= limit; multiple += p)
            {
                crossedOut[multiple] = true;
                baseTable.MarkCell(multiple - 1, "rejected");
            }
        }
        return primes;
    }

    /// <summary>Return the primes from low to high, sieving `block` numbers at a time. 0 <= low <= high < 2^31.</summary>
    public static List<int> Primes(int low, int high, int block, Tracer t)
    {
        int limit = IntegerSquareRoot(high); // a composite up to high has a prime factor no larger than this
        t.Set("√high", limit);
        List<int> primes = BasePrimes(limit, t);
        TracedGrid segments = t.Grid("segments", NumberTable(low, high, block));
        var found = new List<int>();
        // Positions are 64-bit: near 2^31, lo + block and the multiples of p would overflow an int.
        for (long lo = low; lo <= high; lo += block)
        {
            long hi = Math.Min(lo + block - 1, high);
            t.Enter("segment", [("lo", lo), ("hi", hi)]);
            bool[] crossedOut = new bool[hi - lo + 1]; // memory for one block only
            foreach (int p in primes)
            {
                if ((long)p * p > hi)
                {
                    break; // this prime, and every later one, has no composite multiple to cross out here
                }
                long first = Math.Max((long)p * p, (lo + p - 1) / p * p); // the first multiple of p in the block, but never p itself
                t.Set("p", p);
                t.Set("first multiple", first);
                for (long multiple = first; multiple <= hi; multiple += p)
                {
                    crossedOut[multiple - lo] = true;
                    segments.MarkCell((int)(multiple - low), "rejected");
                }
            }
            for (long k = lo; k <= hi; k++)
            {
                if (k >= 2 && !crossedOut[k - lo])
                {
                    found.Add((int)k);
                    segments.MarkCell((int)(k - low), "done");
                }
            }
            t.Set("p", null);
            t.Set("first multiple", null);
            t.Exit();
        }
        t.Note($"{found.Count} primes from {low} to {high}, using {primes.Count} base primes and {block} flags at a time");
        return found;
    }

    public static void Run(JsonElement input, Tracer t) =>
        Primes(input.GetProperty("low").GetInt32(), input.GetProperty("high").GetInt32(), input.GetProperty("block").GetInt32(), t);
}
