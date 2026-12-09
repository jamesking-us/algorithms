// Euler's totient: φ(n) counts the numbers from 1 to n that share no factor with n. Found for one number from its
// prime factors, and for every number up to a limit by a sieve that applies the same formula to all of them at once.
using System.Text.Json;
using Algoviz;

namespace Topics.Mathematics;

public static class EulerTotient
{
    private const int Prime = 0, Power = 1, Phi = 2; // the columns of the factor table
    private const int Width = 10; // numbers per row of the sieve table, so that k sits in row k / 10, column k % 10

    /// <summary>How many different primes divide n, so that the factor table has a row for each.</summary>
    public static int CountPrimeFactors(int n)
    {
        int count = 0;
        for (long p = 2; p * p <= n; p++)
        {
            if (n % p == 0)
            {
                count++;
                while (n % p == 0)
                {
                    n /= (int)p;
                }
            }
        }
        return count + (n > 1 ? 1 : 0);
    }

    /// <summary>
    /// Return φ(n) from the prime factors of n, found by trial division: φ(n) = n · (1 - 1/p) for each prime p dividing n.
    /// n must be from 1 to 2^31 - 1.
    /// </summary>
    public static int Totient(int n, Tracer t)
    {
        int rows = CountPrimeFactors(n);
        List<string> rowLabels = ["start", .. Enumerable.Range(1, rows).Select(i => i.ToString())];
        TracedGrid table = t.Table("factors of " + n, rowLabels, ["p", "power", "φ"]);
        int phi = n; // start from all n numbers, then strike out the multiples of each prime factor in turn
        table.Set(0, Phi, phi);
        int row = 0;
        int rest = n; // what is left of n once the primes found so far are divided out
        // p * p is computed in 64 bits: for a prime rest near 2^31, p passes 46340 and p * p passes 2^31.
        for (long p = 2; p * p <= rest; p++) // a composite rest has a prime factor no larger than its square root
        {
            int prime = (int)p;
            if (rest % prime == 0)
            {
                int power = 0;
                while (rest % prime == 0)
                {
                    rest /= prime;
                    power++;
                }
                phi = phi / prime * (prime - 1); // one number in every p is a multiple of p: keep the other p - 1
                row++;
                table.Set(row, Prime, prime);
                table.Set(row, Power, power);
                table.Set(row, Phi, phi);
            }
        }
        if (rest > 1) // what is left has no factor up to its square root: it is a prime
        {
            phi = phi / rest * (rest - 1);
            row++;
            table.Set(row, Prime, rest);
            table.Set(row, Power, 1);
            table.Set(row, Phi, phi);
        }
        table.Mark(row, Phi, "path");
        t.Note($"φ({n}) = {phi}: that many numbers from 1 to {n} share no factor with it");
        return phi;
    }

    /// <summary>The numbers 0..n, ten to a row, as the starting values phi[k] = k; 0, which has no φ, is left blank.</summary>
    public static JsonElement SieveTable(int n)
    {
        var numbers = new List<int?>();
        for (int k = 0; k <= n; k++)
        {
            numbers.Add(k >= 1 ? k : null);
        }
        while (numbers.Count % Width != 0)
        {
            numbers.Add(null);
        }
        List<int?[]> rows = numbers.Chunk(Width).ToList();
        var rowLabels = Enumerable.Range(0, rows.Count).Select(r => (r * Width).ToString()).ToList();
        var colLabels = Enumerable.Range(0, Width).Select(c => "+" + c).ToList();
        return JsonSerializer.SerializeToElement(new { values = rows, row_labels = rowLabels, col_labels = colLabels });
    }

    /// <summary>Turn phi[k] = k into φ(k) for every k up to n: each prime p multiplies all of its multiples by (1 - 1/p).</summary>
    public static void TotientSieve(TracedGrid phi, int n, Tracer t)
    {
        for (int p = 2; p <= n; p++)
        {
            if (phi.Get(phi.Row(p), phi.Col(p)) != p)
            {
                continue; // a smaller prime has already changed it, so p is not prime
            }
            t.Set("p", p);
            phi.MarkCell(p, "done"); // untouched by every smaller prime: p is prime
            for (int multiple = p; multiple <= n; multiple += p)
            {
                int value = phi.Get(phi.Row(multiple), phi.Col(multiple));
                phi.SetCell(multiple, value / p * (p - 1)); // exact: only smaller primes have divided it, so p still does
            }
        }
        t.Set("p", null);
    }

    public static void Run(JsonElement input, Tracer t)
    {
        int number = input.GetProperty("number").GetInt32();
        Totient(number, t);
        int n = input.GetProperty("n").GetInt32();
        TracedGrid phi = t.Grid("phi", SieveTable(n));
        t.Note($"Now every number up to {n} at once: phi[k] starts at k, found at row label + column label");
        TotientSieve(phi, n, t);
        if (number <= n)
        {
            phi.MarkCell(number, "target");
            int value = phi.Get(phi.Row(number), phi.Col(number));
            t.Note($"The sieve agrees: phi[{number}] = {value}");
        }
    }
}
