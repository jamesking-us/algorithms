// Matrix exponentiation: the nth Fibonacci number from the nth power of a 2 × 2 matrix, found by repeated squaring.
using System.Text.Json;
using Algoviz;

namespace Topics.Mathematics;

public static class MatrixExponentiation
{
    /// <summary>The bits of n as they are written in binary: the most significant first.</summary>
    public static List<int> BinaryDigits(int n)
    {
        List<int> digits = [n % 2];
        n /= 2;
        while (n > 0)
        {
            digits.Add(n % 2);
            n /= 2;
        }
        digits.Reverse();
        return digits;
    }

    /// <summary>
    /// Write a × b into product, which may be a or b itself: every entry is worked out before any is written.
    /// With a modulus of 0 nothing is reduced, and the entries must stay below 2^31.
    /// </summary>
    public static void Multiply(TracedGrid a, TracedGrid b, TracedGrid product, long modulus)
    {
        long[,] entries = new long[2, 2];
        for (int i = 0; i < 2; i++)
        {
            for (int j = 0; j < 2; j++)
            {
                long total = 0;
                for (int k = 0; k < 2; k++) // row i of a times column j of b
                {
                    long left = a.Get(i, k);
                    long right = b.Get(k, j);
                    total += left * right;
                }
                entries[i, j] = modulus > 0 ? total % modulus : total;
            }
        }
        for (int i = 0; i < 2; i++)
        {
            for (int j = 0; j < 2; j++)
            {
                product.Set(i, j, (int)entries[i, j]);
            }
        }
    }

    /// <summary>
    /// Return the nth Fibonacci number, modulo modulus unless it is 0. Without a modulus n must be at most 45.
    /// [[1, 1], [1, 0]] to the power n is [[F(n + 1), F(n)], [F(n), F(n - 1)]]: each multiplication by the matrix
    /// moves the pair (F(k + 1), F(k)) one step along.
    /// </summary>
    public static int Fibonacci(int n, int modulus, Tracer t)
    {
        List<string> labels = ["0", "1"];
        TracedGrid result = t.Table("result", labels, labels);
        for (int i = 0; i < 2; i++)
        {
            for (int j = 0; j < 2; j++)
            {
                result.Set(i, j, i == j ? 1 : 0); // the identity: the matrix to the power 0
            }
        }
        TracedGrid power = t.Table("power", labels, labels);
        for (int i = 0; i < 2; i++)
        {
            for (int j = 0; j < 2; j++)
            {
                power.Set(i, j, i == 1 && j == 1 ? 0 : 1); // the matrix to the power 1, then 2, 4, 8, ...
            }
        }
        List<int> digits = BinaryDigits(n);
        int count = digits.Count;
        // The bit under k is worth 2^k.
        List<string> places = Enumerable.Range(0, count).Reverse().Select(k => k.ToString()).ToList();
        TracedGrid bits = t.Grid("bits of n",
            JsonSerializer.SerializeToElement(new { values = new[] { digits }, row_labels = new[] { "n" }, col_labels = places }));
        for (int i = count - 1; i >= 0; i--) // from the least significant bit
        {
            if (bits.Get(0, i) == 1)
            {
                Multiply(result, power, result, modulus); // this power of two is part of n
                bits.Mark(0, i, "path");
            }
            if (i > 0) // after the last bit, another square would never be used
            {
                Multiply(power, power, power, modulus);
                t.Set("power of the matrix", 1L << (count - i));
            }
        }
        int answer = result.Get(0, 1);
        result.Mark(0, 1, "path");
        t.Set("F(n)", answer);
        if (modulus > 0)
        {
            t.Note($"F({n}) leaves {answer} when divided by {modulus}");
        }
        else
        {
            t.Note($"F({n}) = {answer}");
        }
        return answer;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        int modulus = input.TryGetProperty("modulus", out JsonElement given) ? given.GetInt32() : 0;
        Fibonacci(input.GetProperty("n").GetInt32(), modulus, t);
    }
}
