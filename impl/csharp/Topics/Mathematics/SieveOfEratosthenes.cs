// Sieve of Eratosthenes: find every prime up to n by crossing out the multiples of each prime.
using System.Text.Json;
using Algoviz;

namespace Topics.Mathematics;

public static class SieveOfEratosthenes
{
    /// <summary>Return the primes up to n. The table shows 1..n in reading order, with 1 left blank.</summary>
    public static List<int> Primes(TracedGrid numbers, Tracer t, int n)
    {
        bool[] crossedOut = new bool[n + 1];
        var primes = new List<int>();
        for (int p = 2; p <= n; p++)
        {
            if (crossedOut[p])
            {
                continue; // p is a multiple of a smaller prime
            }
            primes.Add(p);
            t.Set("p", p);
            numbers.MarkCell(p - 1, "done"); // nothing smaller divides p: it is prime
            for (long multiple = (long)p * p; multiple <= n; multiple += p) // smaller multiples have a smaller prime factor
            {
                crossedOut[multiple] = true;
                numbers.MarkCell((int)multiple - 1, "rejected");
            }
        }
        return primes;
    }

    public static void Run(JsonElement input, Tracer t) =>
        Primes(t.Grid("numbers", input.GetProperty("numbers")), t, input.GetProperty("n").GetInt32());
}
