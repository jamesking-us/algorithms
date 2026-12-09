// The Miller-Rabin primality test: look for a base whose powers prove that n is composite.
using System.Text.Json;
using Algoviz;

namespace Topics.Mathematics;

public static class MillerRabin
{
    private static readonly int[] Bases = [2, 3, 5, 7]; // no composite below 3,215,031,751 fools all four

    /// <summary>
    /// base to the power exponent, modulo modulus, by repeated squaring. The modulus is from 2 to 2^31 - 1.
    /// </summary>
    public static long PowerMod(long @base, long exponent, long modulus)
    {
        long result = 1;
        long square = @base % modulus;
        while (exponent > 0)
        {
            if (exponent % 2 == 1)
            {
                result = result * square % modulus;
            }
            square = square * square % modulus;
            exponent /= 2;
        }
        return result;
    }

    /// <summary>Is n prime? n must be below 2^31, so that a product of two remainders fits in 64 bits.</summary>
    public static bool IsPrime(long n, Tracer t)
    {
        if (n < 2)
        {
            t.Note($"{n} is below 2, and the primes start at 2");
            return false;
        }
        if (n % 2 == 0)
        {
            t.Note(n == 2 ? "2 is the only even prime" : $"{n} is even: 2 divides it");
            return n == 2;
        }

        // Write n - 1 as d times a power of two, with d odd.
        long d = n - 1;
        int s = 0;
        t.Set("d", d);
        t.Set("s", s);
        while (d % 2 == 0)
        {
            d /= 2;
            s++;
            t.Set("d", d);
            t.Set("s", s);
        }
        t.Note($"{n} − 1 = {d} × {1L << s}, and {d} is odd");

        int[] bases = Bases.Where(a => a < n).ToArray();
        List<string> exponents = Enumerable.Range(0, s).Select(r => $"{d << r}").ToList(); // d, 2d, 4d, ... up to (n - 1) / 2
        TracedGrid powers = t.Table("powers", bases.Select(a => $"{a}").ToList(), exponents); // powers[a][e] = a^e mod n
        TracedList witnesses = t.List("witnesses");
        for (int row = 0; row < bases.Length; row++)
        {
            long x = PowerMod(bases[row], d, n);
            powers.Set(row, 0, (int)x);
            int column = 0;
            bool passed = x == 1 || x == n - 1;
            while (!passed && column < s - 1)
            {
                x = x * x % n; // the next power in the row is the square of this one
                column++;
                powers.Set(row, column, (int)x);
                passed = x == n - 1;
            }
            if (passed)
            {
                powers.Mark(row, column, "done"); // a prime would do this too: the base says nothing against n
            }
            else
            {
                powers.Mark(row, column, "rejected"); // no prime leaves such a row: n is composite
                witnesses.Append(bases[row]);
            }
        }

        bool prime = witnesses.Count == 0;
        t.Set("prime", prime ? "yes" : "no");
        if (prime)
        {
            t.Note($"No base is a witness, and no composite below 3,215,031,751 fools all of 2, 3, 5 and 7: {n} is prime");
        }
        else
        {
            t.Note($"One witness is proof enough: {n} is composite");
        }
        return prime;
    }

    public static void Run(JsonElement input, Tracer t) => IsPrime(input.GetProperty("n").GetInt64(), t);
}
