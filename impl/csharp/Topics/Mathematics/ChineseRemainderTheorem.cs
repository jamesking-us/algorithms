// Chinese remainder theorem: find x from its remainders, combining the congruences x ≡ a (mod m) two at a time.
using System.Text.Json;
using Algoviz;

namespace Topics.Mathematics;

public static class ChineseRemainderTheorem
{
    private const int A = 0, M = 1, Check = 2; // the columns of the congruence table
    private const int X = 0, Modulus = 1, Gcd = 2, Inverse = 3, K = 4; // the columns of the table of combined congruences

    /// <summary>Return g, the greatest common divisor of a and b, with a·x + b·y = g (its own topic: Extended Euclid).</summary>
    public static (long G, long X, long Y) ExtendedGcd(long a, long b)
    {
        (long oldR, long r) = (a, b);
        (long oldX, long x) = (1, 0);
        (long oldY, long y) = (0, 1);
        while (r != 0)
        {
            long q = oldR / r;
            (oldR, r) = (r, oldR - q * r);
            (oldX, x) = (x, oldX - q * x);
            (oldY, y) = (y, oldY - q * y);
        }
        return (oldR, oldX, oldY);
    }

    /// <summary>The remainder of a divided by m, from 0 to m - 1 even when a is negative.</summary>
    public static long FloorMod(long a, long m) => (a % m + m) % m;

    /// <summary>
    /// Return x and M: every number ≡ x (mod M) satisfies all the congruences x ≡ a (mod m), or null if none does.
    /// Each pair is (a, m) with 0 <= a < m. The least common multiple of the moduli must be below 2^31.
    /// </summary>
    public static (int X, int M)? ChineseRemainder(IReadOnlyList<(int A, int M)> congruences, Tracer t)
    {
        int count = congruences.Count;
        TracedGrid table = t.Table("congruences", Enumerable.Range(1, count).Select(i => i.ToString()).ToList(), ["a", "m", "x mod m"]);
        for (int i = 0; i < count; i++)
        {
            table.Set(i, A, congruences[i].A);
            table.Set(i, M, congruences[i].M);
        }
        List<string> stepLabels = ["1", .. Enumerable.Range(2, count - 1).Select(i => $"1 to {i}")];
        TracedGrid steps = t.Table("combined", stepLabels, ["x", "M", "g", "inverse", "k"]);
        long x = table.Get(0, A); // the first congruence on its own: x ≡ a (mod m)
        long modulus = table.Get(0, M);
        steps.Set(0, X, (int)x);
        steps.Set(0, Modulus, (int)modulus);
        for (int i = 1; i < count; i++)
        {
            long a = table.Get(i, A);
            long m = table.Get(i, M);
            // Every solution so far is x + modulus·k. Find the k with x + modulus·k ≡ a (mod m), i.e. modulus·k ≡ a − x.
            (long g, long u, _) = ExtendedGcd(modulus, m); // modulus·u + m·v = g
            steps.Set(i, Gcd, (int)g);
            long difference = a - x;
            if (difference % g != 0)
            {
                // modulus·k − (a − x) is a multiple of m, so g, which divides both modulus and m, must divide a − x.
                steps.Mark(i, Gcd, "rejected");
                t.Note($"{g} divides both moduli but not {a} − {x} = {difference}: no number satisfies them all");
                return null;
            }
            long step = m / g; // k only matters modulo m / g
            long inverse = FloorMod(u, step); // (modulus / g)·u ≡ 1 (mod m / g)
            steps.Set(i, Inverse, (int)inverse);
            long k = FloorMod(difference / g, step) * inverse % step;
            steps.Set(i, K, (int)k);
            x = x + modulus * k;
            modulus = modulus / g * m; // the least common multiple of the moduli so far
            steps.Set(i, X, (int)x);
            steps.Set(i, Modulus, (int)modulus);
            t.Note($"x = {x} works for congruences 1 to {i + 1}, and so does every number that differs from it by a multiple of {modulus}");
        }
        steps.Mark(count - 1, X, "path");
        steps.Mark(count - 1, Modulus, "path");
        for (int i = 0; i < count; i++) // check: divide x by each modulus
        {
            int m = table.Get(i, M);
            table.Set(i, Check, (int)(x % m));
            table.Mark(i, Check, "done");
        }
        return ((int)x, (int)modulus);
    }

    public static void Run(JsonElement input, Tracer t)
    {
        var congruences = input.GetProperty("congruences").EnumerateArray()
            .Select(pair => (pair[0].GetInt32(), pair[1].GetInt32())).ToList();
        ChineseRemainder(congruences, t);
    }
}
