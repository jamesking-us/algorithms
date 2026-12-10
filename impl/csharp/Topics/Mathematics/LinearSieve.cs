// Linear sieve (Euler's sieve): find every prime up to n, crossing out each composite exactly once.
//
// Every composite c is p·i for exactly one pair in which p is the smallest prime factor of c. The sieve
// visits each i in turn and crosses out p·i for the primes p found so far, stopping at the first p that
// divides i: beyond it, p·i would have a smaller prime factor than p, and some other i will cross it out.
// Each number's smallest prime factor is recorded on the way.
using System.Text.Json;
using Algoviz;

namespace Topics.Mathematics;

public static class LinearSieve
{
    /// <summary>
    /// Return the primes up to n. Both tables show 1..n in reading order, with 1 left blank; factors
    /// receives the smallest prime factor of every number, and primes fills from the left.
    /// </summary>
    public static List<int> Sieve(TracedGrid numbers, TracedGrid factors, TracedArray primes, Tracer t, int n)
    {
        int[] smallest = new int[n + 1]; // 0: not crossed out yet
        int found = 0;
        int crossings = 0;
        for (int i = 2; i <= n; i++)
        {
            if (smallest[i] == 0) // nothing crossed i out: it is prime
            {
                smallest[i] = i;
                numbers.MarkCell(i - 1, "done");
                factors.SetCell(i - 1, i);
                primes.Set(found, i);
                found++;
            }
            numbers.MarkCell(i - 1, "active");
            int stoppedAt = -1;
            for (int k = 0; k < found; k++)
            {
                int p = primes.Get(k);
                if (p * i > n)
                {
                    break; // every later product is larger still
                }
                smallest[p * i] = p; // p is no larger than the smallest prime factor of i, so it is that of p·i
                crossings++;
                numbers.MarkCell(p * i - 1, "rejected");
                factors.SetCell(p * i - 1, p);
                if (i % p == 0)
                {
                    stoppedAt = k;
                    primes.Mark(k, "pivot");
                    break; // a larger prime q would give q·i, whose smallest factor is p, not q
                }
            }
            if (stoppedAt >= 0)
            {
                primes.Mark(stoppedAt, "idle");
            }
            numbers.MarkCell(i - 1, smallest[i] == i ? "done" : "rejected");
        }
        t.Note($"{found} primes, and {crossings} crossings for the {n - 1 - found} composites: each crossed out once");
        var result = new List<int>();
        for (int k = 0; k < found; k++)
        {
            result.Add(primes.Peek(k));
        }
        return result;
    }

    /// <summary>For comparison: run the sieve of Eratosthenes, counting in times how often each number is crossed out.</summary>
    public static int EratosthenesCrossings(TracedGrid times, Tracer t, int n)
    {
        int[] crossed = new int[n + 1];
        int total = 0;
        for (int p = 2; p <= n; p++)
        {
            if (crossed[p] > 0)
            {
                continue;
            }
            t.Set("p", p);
            for (int multiple = p * p; multiple <= n; multiple += p) // every prime crosses out all its multiples
            {
                crossed[multiple]++;
                total++;
                times.SetCell(multiple - 1, crossed[multiple]);
                if (crossed[multiple] > 1)
                {
                    times.MarkCell(multiple - 1, "frontier"); // crossed out again
                }
            }
        }
        t.Note($"Eratosthenes crosses out {total} times: numbers with several prime factors are hit once by each");
        return total;
    }

    /// <summary>How many primes there are up to n, so that the primes array has a slot for each.</summary>
    public static int PrimeCount(int n)
    {
        bool[] composite = new bool[n + 1];
        int count = 0;
        for (int i = 2; i <= n; i++)
        {
            if (!composite[i])
            {
                count++;
                for (int multiple = i * i; multiple <= n; multiple += i)
                {
                    composite[multiple] = true;
                }
            }
        }
        return count;
    }

    /// <summary>1..n in rows of the given width, with 1 left blank.</summary>
    private static int?[][] Layout(int n, int columns)
    {
        var rows = new List<int?[]>();
        for (int start = 1; start <= n; start += columns)
        {
            var row = new int?[columns];
            for (int c = 0; c < columns; c++)
            {
                int value = start + c;
                row[c] = value > 1 && value <= n ? value : null;
            }
            rows.Add(row);
        }
        return [.. rows];
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("pivot", "Divides i");
        int n = input.GetProperty("n").GetInt32();
        int columns = input.GetProperty("columns").GetInt32();
        TracedGrid numbers = t.Grid("numbers", JsonSerializer.SerializeToElement(new { values = Layout(n, columns) }));
        string[] rowLabels = Enumerable.Range(0, (n + columns - 1) / columns).Select(r => $"{r * columns}").ToArray();
        string[] colLabels = Enumerable.Range(1, columns).Select(c => $"{c}").ToArray(); // the number in a cell is its row label plus its column label
        TracedGrid factors = t.Table("smallest factor", rowLabels, colLabels);
        TracedArray primes = t.Array("primes", new int[PrimeCount(n)]);
        primes.Extent(0, primes.Length);
        Sieve(numbers, factors, primes, t, n);
        if (input.TryGetProperty("compare", out JsonElement compare) && compare.GetBoolean())
        {
            t.Legend("frontier", "Crossed again");
            TracedGrid times = t.Table("Eratosthenes crossings", rowLabels, colLabels);
            EratosthenesCrossings(times, t, n);
        }
    }
}
