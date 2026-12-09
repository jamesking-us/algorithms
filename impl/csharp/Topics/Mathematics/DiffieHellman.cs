// Diffie-Hellman key exchange, small enough to follow: two people agree on a secret number while everything they send is overheard.
using System.Text.Json;
using Algoviz;

namespace Topics.Mathematics;

public static class DiffieHellman
{
    private const int P = 0, G = 1, A = 2, B = 3; // the columns of the public table: what an eavesdropper sees
    private const int Secret = 0, Sends = 1, Receives = 2, Shared = 3; // the columns of the parties table
    private const int Alice = 0, Bob = 1; // its rows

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

    /// <summary>A table of the bits of an exponent, the most significant on the left.</summary>
    public static TracedGrid BitsOf(int exponent, string name, Tracer t)
    {
        List<int> digits = BinaryDigits(exponent);
        // The bit under k is worth 2^k.
        List<string> places = Enumerable.Range(0, digits.Count).Reverse().Select(k => k.ToString()).ToList();
        return t.Grid("bits of " + name,
            JsonSerializer.SerializeToElement(new { values = new[] { digits }, row_labels = new[] { name }, col_labels = places }));
    }

    /// <summary>
    /// Return value to the power whose bits are in the table, modulo modulus, squaring once for each bit.
    /// The modulus must be below 2^31, so that every product is below 2^62.
    /// </summary>
    public static int PowerMod(int value, TracedGrid bits, int modulus, Tracer t)
    {
        int count = bits.Cols;
        for (int i = 0; i < count; i++)
        {
            if (bits.Value(0, i) == 1)
            {
                bits.Mark(0, i, "idle"); // clear the marks left by an earlier use of the same exponent
            }
        }
        long result = 1 % modulus;
        long square = value % modulus; // the base to the power 1, then 2, 4, 8, ...
        t.Set("result", result);
        t.Set("square", square);
        for (int i = count - 1; i >= 0; i--) // from the least significant bit
        {
            if (bits.Get(0, i) == 1)
            {
                result = result * square % modulus; // this power of two is part of the exponent
                bits.Mark(0, i, "path");
                t.Set("result", result);
            }
            if (i > 0) // after the last bit, another square would never be used
            {
                square = square * square % modulus;
                t.Set("square", square);
            }
        }
        t.Set("square", null);
        t.Set("result", null);
        return (int)result;
    }

    /// <summary>
    /// Run the exchange; return the table of what was sent in the open, and the shared secret.
    /// p is a prime below 2^31, g a number from 2 to p - 1, and a and b the secret exponents, from 1 to p - 2.
    /// </summary>
    public static (TracedGrid Public, int Secret) Exchange(int p, int g, int a, int b, Tracer t)
    {
        TracedGrid open = t.Table("public", ["sent"], ["p", "g", "A", "B"]);
        open.Set(0, P, p);
        open.Set(0, G, g);
        TracedGrid parties = t.Table("parties", ["Alice", "Bob"], ["secret", "sends", "receives", "shared"]);
        parties.Set(Alice, Secret, a);
        parties.Set(Bob, Secret, b);
        TracedGrid bitsA = BitsOf(a, "a", t);
        TracedGrid bitsB = BitsOf(b, "b", t);

        t.Note("Alice sends A = g^a mod p. Working back from A to a is the discrete logarithm problem");
        int aPublic = PowerMod(g, bitsA, p, t);
        parties.Set(Alice, Sends, aPublic);
        open.Set(0, A, aPublic);
        t.Note("Bob sends B = g^b mod p");
        int bPublic = PowerMod(g, bitsB, p, t);
        parties.Set(Bob, Sends, bPublic);
        open.Set(0, B, bPublic);

        parties.Set(Alice, Receives, bPublic);
        parties.Set(Bob, Receives, aPublic);
        t.Note("Alice raises B to her secret a: (g^b)^a = g^(a·b)");
        int aliceSecret = PowerMod(bPublic, bitsA, p, t);
        parties.Set(Alice, Shared, aliceSecret);
        t.Note("Bob raises A to his secret b: (g^a)^b = g^(a·b), the same number");
        int bobSecret = PowerMod(aPublic, bitsB, p, t);
        parties.Set(Bob, Shared, bobSecret);
        parties.Mark(Alice, Shared, "path");
        parties.Mark(Bob, Shared, "path");
        return (open, aliceSecret);
    }

    /// <summary>Find the shared secret from the public numbers alone, by trying every exponent x until g^x = A. Only for a small p.</summary>
    public static int Eavesdrop(TracedGrid open, Tracer t)
    {
        int p = open.Get(0, P);
        int g = open.Get(0, G);
        int aPublic = open.Get(0, A);
        t.Note($"An eavesdropper has p, g, A and B. Try g^x for x = 1, 2, 3, ... until it equals A = {aPublic}");
        TracedGrid tries = t.Table("g^x", ["g^x"], Enumerable.Range(1, p - 1).Select(x => x.ToString()).ToList());
        long value = 1;
        int x = 0;
        while (true) // A is a power of g, and g^(p - 1) = 1, so this stops by x = p - 1
        {
            x++;
            value = value * g % p;
            tries.Set(0, x - 1, (int)value);
            if (value == aPublic)
            {
                break;
            }
        }
        tries.Mark(0, x - 1, "target");
        t.Note($"g^{x} = A, so {x} does the work of Alice's secret: raise B to it");
        int bPublic = open.Get(0, B);
        TracedGrid bitsX = BitsOf(x, "x", t);
        int secret = PowerMod(bPublic, bitsX, p, t);
        t.Set("overheard secret", secret);
        return secret;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        (TracedGrid open, _) = Exchange(input.GetProperty("p").GetInt32(), input.GetProperty("g").GetInt32(),
            input.GetProperty("a").GetInt32(), input.GetProperty("b").GetInt32(), t);
        if (input.TryGetProperty("eavesdrop", out JsonElement eavesdrop) && eavesdrop.GetBoolean())
        {
            Eavesdrop(open, t);
        }
    }
}
