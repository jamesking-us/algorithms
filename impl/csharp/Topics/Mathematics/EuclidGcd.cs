// Euclid's algorithm: the greatest common divisor of two numbers, by taking remainders.
using System.Text.Json;
using Algoviz;

namespace Topics.Mathematics;

public static class EuclidGcd
{
    /// <summary>Return the largest number that divides both a and b. Neither may be negative.</summary>
    public static int Gcd(int a, int b, Tracer t)
    {
        // The picture: a, then b, then every remainder. Each is the remainder of the two before it.
        int[] numbers = new int[2 + CountDivisions(a, b)];
        numbers[0] = a;
        numbers[1] = b;
        TracedArray remainders = t.Array("remainders", numbers);
        int i = 1; // remainders[i - 1] is a and remainders[i] is b
        remainders.Range("current pair", i - 1, i);
        t.Set("a", a);
        t.Set("b", b);
        while (b != 0)
        {
            (a, b) = (b, a % b); // whatever divides both a and b divides a % b too, and the other way round
            i++;
            remainders.Set(i, b);
            remainders.Range("current pair", i - 1, i);
            t.Set("a", a);
            t.Set("b", b);
        }
        remainders.Range("current pair", 0, -1);
        remainders.Mark(i - 1, "path"); // the last remainder that is not zero
        t.Set("gcd", a);
        return a;
    }

    /// <summary>How many divisions the algorithm makes for a and b, so that the picture has a place for each remainder.</summary>
    public static int CountDivisions(int a, int b)
    {
        int count = 0;
        while (b != 0)
        {
            (a, b) = (b, a % b);
            count++;
        }
        return count;
    }

    public static void Run(JsonElement input, Tracer t) =>
        Gcd(input.GetProperty("a").GetInt32(), input.GetProperty("b").GetInt32(), t);
}
