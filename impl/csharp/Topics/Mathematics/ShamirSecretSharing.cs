// Shamir secret sharing over a small prime field. The secret is the constant term of a random polynomial of
// degree k - 1; share x is the polynomial's value at x. Any k shares rebuild the secret by Lagrange interpolation
// at x = 0, while k - 1 shares fit every possible secret equally well.
using System.Text.Json;
using Algoviz;

namespace Topics.Mathematics;

public static class ShamirSecretSharing
{
    // Columns of the interpolation table.
    private const int ColX = 0, ColY = 1, ColNumerator = 2, ColDenominator = 3, ColInverse = 4, ColTerm = 5;

    /// <summary>The number b with a * b = 1 (mod p), by the extended Euclidean algorithm. `a` is not a multiple of p.</summary>
    public static int Inverse(int a, int p)
    {
        int rOld = a, r = p;
        int sOld = 1, s = 0; // rOld = sOld * a (mod p) and r = s * a (mod p) throughout
        while (r != 0)
        {
            int q = rOld / r; // both are positive here, so this is floor division
            (rOld, r) = (r, rOld - q * r);
            (sOld, s) = (s, sOld - q * s);
        }
        return (sOld % p + p) % p;
    }

    /// <summary>A short public fingerprint of the secret: the low 16 bits of the 32-bit FNV-1a hash of its decimal digits.</summary>
    public static int CheckValue(int secret)
    {
        uint h = 2166136261u;
        foreach (char ch in secret.ToString())
        {
            h ^= ch;
            h = unchecked(h * 16777619u);
        }
        return (int)(h & 0xFFFFu);
    }

    public static string Hex4(int value) => value.ToString("x4");

    /// <summary>The polynomial's value at x, by Horner's rule, modulo p.</summary>
    public static int Evaluate(IReadOnlyList<int> coefficients, int x, int p)
    {
        int value = 0;
        for (int j = coefficients.Count - 1; j >= 0; j--)
        {
            value = (value * x + coefficients[j]) % p;
        }
        return value;
    }

    /// <summary>
    /// The value at `at` of the one polynomial of degree below xs.Count through the points, by Lagrange's formula:
    /// the sum over the points j of y_j times the product of (at - x_m) / (x_j - x_m) over the other points m.
    /// With a table, each point's working is shown in its row.
    /// </summary>
    public static int Interpolate(IReadOnlyList<int> xs, IReadOnlyList<int> ys, int at, int p, TracedGrid? work)
    {
        int total = 0;
        for (int j = 0; j < xs.Count; j++)
        {
            int numerator = 1;
            int denominator = 1;
            for (int m = 0; m < xs.Count; m++)
            {
                if (m != j)
                {
                    numerator = numerator * ((at - xs[m] + p) % p) % p;
                    denominator = denominator * ((xs[j] - xs[m] + p) % p) % p;
                }
            }
            int inv = Inverse(denominator, p);
            int term = ys[j] * numerator % p * inv % p;
            if (work != null)
            {
                work.Set(j, ColNumerator, numerator);
                work.Set(j, ColDenominator, denominator);
                work.Set(j, ColInverse, inv);
                work.Set(j, ColTerm, term);
            }
            total = (total + term) % p;
        }
        return total;
    }

    /// <summary>Choose the polynomial and hand out shares 1 to n. Returns the shares table.</summary>
    public static TracedGrid Deal(int secret, int k, int n, int p, Prng prng, Tracer t)
    {
        var coefficients = new List<int> { secret };
        for (int j = 1; j < k; j++)
        {
            coefficients.Add(prng.NextInt(p));
        }
        t.LabelledArray("coefficients", coefficients, Enumerable.Range(0, k).Select(j => $"a{j}").ToList());
        TracedGrid shares = t.Table("shares", ["dealt", "received"], Enumerable.Range(1, n).Select(x => $"x={x}").ToList());
        for (int x = 1; x <= n; x++)
        {
            shares.Set(0, x - 1, Evaluate(coefficients, x, p));
        }
        return shares;
    }

    /// <summary>
    /// Deal the shares, then try to rebuild the secret from the ones listed in `use`. Returns what was rebuilt,
    /// or -1 if too few shares were used.
    /// </summary>
    public static int Shamir(JsonElement input, Tracer t)
    {
        int p = input.GetProperty("prime").GetInt32();
        int k = input.GetProperty("k").GetInt32();
        int n = input.GetProperty("n").GetInt32();
        int secret = input.GetProperty("secret").GetInt32();
        t.Set("modulus", p);
        t.Note($"The secret, {secret}, is a0, the constant term of a polynomial of degree {k - 1} whose other " +
               $"coefficients are random. Share x is the polynomial's value at x, for x = 1 to {n}");
        TracedGrid shares = Deal(secret, k, n, p, new Prng(input.GetProperty("seed").GetUInt64()), t);
        int check = CheckValue(secret);
        t.Set("check value", Hex4(check));
        int[] use = input.GetProperty("use").EnumerateArray().Select(v => v.GetInt32()).ToArray();
        var xs = new List<int>();
        var ys = new List<int>();
        foreach (int x in use)
        {
            int y = shares.Value(0, x - 1);
            foreach (JsonElement bad in input.GetProperty("corrupt").EnumerateArray())
            {
                if (bad[0].GetInt32() == x)
                {
                    y = bad[1].GetInt32();
                }
            }
            shares.Set(1, x - 1, y);
            if (y != shares.Value(0, x - 1))
            {
                shares.Mark(1, x - 1, "target");
            }
            xs.Add(x);
            ys.Add(y);
        }
        if (use.Length < k)
        {
            return Guess(xs, ys, n, p, t);
        }
        TracedGrid work = t.Table("interpolation", Enumerable.Range(0, k).Select(j => $"share x={xs[j]}").ToList(),
            ["x", "y", "numerator", "denominator", "inverse", "term"]);
        t.Note($"Any {k} shares fix the polynomial. Its value at x = 0 is the secret: Lagrange's formula with x = 0");
        for (int j = 0; j < k; j++)
        {
            work.Set(j, ColX, xs[j]);
            work.Set(j, ColY, ys[j]);
        }
        int rebuilt = Interpolate(xs.Take(k).ToList(), ys.Take(k).ToList(), 0, p, work);
        t.Set("rebuilt secret", rebuilt);
        if (CheckValue(rebuilt) == check)
        {
            t.Note($"The rebuilt secret is {rebuilt}, and its fingerprint matches the check value {Hex4(check)}");
        }
        else
        {
            t.Note($"The rebuilt secret is {rebuilt}, but its fingerprint is {Hex4(CheckValue(rebuilt))}, not the published " +
                   $"{Hex4(check)}: some share is wrong. Interpolation alone cannot tell which");
        }
        return rebuilt;
    }

    /// <summary>
    /// With one share too few, try every candidate secret: each gives a different polynomial through the shares,
    /// so each implies a different value for a share nobody has shown. All are equally possible.
    /// </summary>
    public static int Guess(List<int> xs, List<int> ys, int n, int p, Tracer t)
    {
        int unseen = 1; // the first share not shown
        while (unseen < n && xs.Contains(unseen))
        {
            unseen++;
        }
        t.Note($"Only {xs.Count} shares. Try each possible secret s: the polynomial through (0, s) and the shares exists " +
               $"for every s. Below, the value it gives share {unseen}");
        TracedArray implied = t.LabelledArray($"share {unseen} for each guess", new int[p],
            Enumerable.Range(0, p).Select(s => s.ToString()).ToList());
        for (int s = 0; s < p; s++)
        {
            int value = Interpolate([0, .. xs], [s, .. ys], unseen, p, null);
            implied.Set(s, value);
        }
        t.Note($"Every guess fits, and each gives share {unseen} a different value: the {xs.Count} shares say nothing at all " +
               "about the secret");
        return -1;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("target", "Corrupted");
        Shamir(input, t);
    }
}
