// Fast exponentiation: raise a number to a large power, modulo m, by squaring instead of multiplying one at a time.
using System.Text.Json;
using Algoviz;

namespace Topics.Mathematics;

public static class FastExponentiation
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

    /// <summary>Return value to the power exponent, modulo modulus. The modulus must be below 2^31.</summary>
    public static int PowerMod(int value, int exponent, int modulus, Tracer t)
    {
        TracedArray bits = t.Array("bits", BinaryDigits(exponent));
        // Two numbers below 2^31 have a product below 2^62, which 64 bits hold.
        long result = 1 % modulus;
        long square = value % modulus; // the base to the power 1, then 2, 4, 8, ...: squared once for each bit
        int multiplications = 0;
        t.Set("result", result);
        t.Set("square", square);
        for (int i = bits.Length - 1; i >= 0; i--) // from the least significant bit
        {
            bits.Range("bits left", 0, i);
            if (bits.Get(i) == 1)
            {
                result = result * square % modulus; // this power of two is part of the exponent
                multiplications++;
                bits.Mark(i, "path");
                t.Set("result", result);
            }
            if (i > 0) // after the last bit, another square would never be used
            {
                square = square * square % modulus;
                multiplications++;
                t.Set("square", square);
            }
        }
        bits.Range("bits left", 0, -1);
        t.Set("multiplications", multiplications);
        t.Note($"Multiplying by the base one step at a time would take {Math.Max(exponent - 1, 0)} multiplications");
        return (int)result;
    }

    public static void Run(JsonElement input, Tracer t) =>
        PowerMod(input.GetProperty("base").GetInt32(), input.GetProperty("exponent").GetInt32(),
            input.GetProperty("modulus").GetInt32(), t);
}
