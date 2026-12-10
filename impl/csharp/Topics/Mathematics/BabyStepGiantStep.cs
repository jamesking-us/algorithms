// Baby-step giant-step: solve a^x ≡ b (mod p) in about √p steps instead of p.
//
// Write the unknown exponent as x = i·m + j with m about √p and 0 ≤ i, j < m. Then a^x = b becomes
// a^j = b · a^(−m·i). Store the m baby steps a^0, a^1, ..., a^(m−1) in a hash table, then take giant
// steps b, b·a^(−m), b·a^(−2m), ... and look each one up. The first match gives x.
using System.Text.Json;
using Algoviz;

namespace Topics.Mathematics;

public static class BabyStepGiantStep
{
    private const int Baby = 0; // the rows of the steps table
    private const int Giant = 1;

    /// <summary>base to the power exponent, modulo modulus, by repeated squaring. The modulus is below 2^31.</summary>
    public static long PowerMod(long b, long exponent, long modulus)
    {
        long result = 1 % modulus;
        b %= modulus;
        while (exponent > 0)
        {
            if (exponent % 2 == 1)
            {
                result = result * b % modulus;
            }
            b = b * b % modulus;
            exponent /= 2;
        }
        return result;
    }

    /// <summary>The exponent stored with key in the table, or −1 if key is not there.</summary>
    private static int Find(TracedBuckets table, int key)
    {
        int bucket = key % table.Count;
        table.Probe(bucket);
        for (int i = 0; i < table.Size(bucket); i++)
        {
            if (table.Key(bucket, i) == key)
            {
                return table.Value(bucket, i);
            }
        }
        return -1;
    }

    /// <summary>
    /// Return the smallest x ≥ 0 with a^x ≡ b (mod p), or null if there is none.
    /// p is a prime below 2^31, a and b are from 1 to p − 1, and the steps table has a column for each of
    /// the m = ⌈√p⌉ steps.
    /// </summary>
    public static int? DiscreteLog(int a, int b, int p, TracedBuckets table, TracedGrid steps, Tracer t)
    {
        int m = steps.Cols;
        t.Set("m", m);
        // Baby steps: a^j for j = 0 .. m − 1, each stored with its exponent j.
        int value = 1;
        for (int j = 0; j < m; j++)
        {
            steps.Set(Baby, j, value);
            if (Find(table, value) >= 0)
            {
                steps.Mark(Baby, j, "rejected"); // a repeat: the smaller exponent is already stored
            }
            else
            {
                table.Put(value % table.Count, value, j);
            }
            value = (int)((long)value * a % p);
        }
        // Giant steps: b · a^(−m·i) for i = 0 .. m − 1. Multiplying by a^(−m) jumps the exponent back by m.
        int factor = (int)PowerMod(PowerMod(a, p - 2, p), m, p); // a^(−m): by Fermat, a^(p−2) is the inverse of a
        t.Set("a^(-m)", factor);
        int gamma = b % p;
        for (int i = 0; i < m; i++)
        {
            steps.Set(Giant, i, gamma);
            int j = Find(table, gamma);
            if (j >= 0)
            {
                steps.Mark(Baby, j, "path");
                steps.Mark(Giant, i, "path");
                int x = i * m + j;
                t.Set("x", x);
                t.Note($"{a}^{j} ≡ {b} · {a}^(-{m}·{i}) (mod {p}), so {a}^({i}·{m} + {j}) ≡ {b}: x = {x}");
                return x;
            }
            steps.Mark(Giant, i, "visited");
            gamma = (int)((long)gamma * factor % p);
        }
        t.Note($"No giant step meets a baby step: no power of {a} is {b} modulo {p}");
        return null;
    }

    /// <summary>m = ⌈√p⌉, the smallest m with m·m ≥ p, so that i·m + j covers every exponent below p.</summary>
    public static int StepsFor(int p)
    {
        int m = 1;
        while ((long)m * m < p)
        {
            m++;
        }
        return m;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("rejected", "Repeat");
        int a = input.GetProperty("a").GetInt32();
        int b = input.GetProperty("b").GetInt32();
        int p = input.GetProperty("p").GetInt32();
        t.Set("a", a);
        t.Set("b", b);
        t.Set("p", p);
        int m = StepsFor(p);
        TracedBuckets table = t.Buckets("baby steps", input.GetProperty("buckets").GetInt32());
        string[] columns = Enumerable.Range(0, m).Select(k => $"{k}").ToArray();
        TracedGrid steps = t.Table("steps", ["a^j", "b·a^(-m·i)"], columns);
        DiscreteLog(a, b, p, table, steps, t);
    }
}
