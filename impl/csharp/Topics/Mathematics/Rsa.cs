// RSA, small enough to follow: make a key from two primes, then encrypt, decrypt and sign by raising numbers to powers modulo n.
using System.Text.Json;
using Algoviz;

namespace Topics.Mathematics;

public static class Rsa
{
    private const int P = 0, Q = 1, N = 2, Phi = 3, E = 4, D = 5; // the columns of the key
    private const int Quotient = 0, Remainder = 1, Multiple = 2; // the columns of the Euclid table

    public static int Gcd(int a, int b)
    {
        while (b != 0)
        {
            (a, b) = (b, a % b);
        }
        return a;
    }

    /// <summary>How many divisions Euclid's algorithm makes for a and b, so that the table has a row for each.</summary>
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

    /// <summary>
    /// Return the d below phi with e·d leaving 1 when divided by phi, by the extended Euclidean algorithm.
    /// e and phi must share no factor. Only the multiple of e is kept: every row has r ≡ e·y, modulo phi.
    /// </summary>
    public static int Inverse(int e, int phi, Tracer t)
    {
        int rows = CountDivisions(phi, e) + 2;
        TracedGrid table = t.Table("euclid", Enumerable.Range(0, rows).Select(k => k.ToString()).ToList(), ["q", "r", "y"]);
        (int oldR, int oldY) = (phi, 0); // phi ≡ e·0
        table.Set(0, Remainder, oldR);
        table.Set(0, Multiple, oldY);
        (int r, int y) = (e, 1); // e ≡ e·1
        table.Set(1, Remainder, r);
        table.Set(1, Multiple, y);
        int i = 1; // the row that holds r and y
        while (r != 0)
        {
            int q = oldR / r;
            // The row before, minus q times this row: the congruence stays true.
            (oldR, r) = (r, oldR - q * r);
            (oldY, y) = (y, oldY - q * y);
            i++;
            table.Set(i, Quotient, q);
            table.Set(i, Remainder, r);
            table.Set(i, Multiple, y);
        }
        // The last remainder before 0 is the common divisor, 1, so 1 ≡ e·oldY.
        table.Mark(i - 1, Remainder, "path");
        table.Mark(i - 1, Multiple, "path");
        int d = oldY;
        if (d < 0)
        {
            d += phi; // the same number modulo phi, brought into the range 0 to phi - 1
        }
        t.Note($"{e} × {d} leaves 1 when divided by {phi}: d = {d}");
        return d;
    }

    /// <summary>
    /// Return the key table, n, e and d. The public key is n and e; the private key is n and d.
    /// p and q must be different odd primes with a product below 2^31. If e shares a factor with
    /// (p - 1)(q - 1), the next odd numbers are tried.
    /// </summary>
    public static (TracedGrid Key, int N, int E, int D) MakeKey(int p, int q, int e, Tracer t)
    {
        TracedGrid key = t.Table("key", ["key"], ["p", "q", "n", "φ", "e", "d"]);
        key.Set(0, P, p);
        key.Set(0, Q, q);
        int n = p * q;
        key.Set(0, N, n);
        int phi = (p - 1) * (q - 1); // how many numbers below n share no factor with n
        key.Set(0, Phi, phi);
        t.Note($"For every m below n and every k, m to the power k·{phi} + 1 leaves m when divided by n");
        int common = Gcd(e, phi);
        while (common != 1)
        {
            t.Note($"{e} and {phi} share the factor {common}, so {e} has no inverse modulo {phi}: try {e + 2}");
            e += 2;
            common = Gcd(e, phi);
        }
        key.Set(0, E, e);
        int d = Inverse(e, phi, t);
        key.Set(0, D, d);
        // e·d = k·phi + 1, so raising to e and then to d gives back what was there.
        foreach (int column in new[] { N, E })
        {
            key.Mark(0, column, "done");
        }
        key.Mark(0, D, "path");
        t.Note($"Publish n = {n} and e = {e}; keep d secret. Without p and q, finding d means factoring n");
        return (key, n, e, d);
    }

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
    /// Return value to the power exponent, modulo modulus, squaring once for each bit of the exponent.
    /// The modulus must be below 2^31, so that every product is below 2^62.
    /// </summary>
    public static int PowerMod(int value, int exponent, int modulus, string name, Tracer t)
    {
        List<int> digits = BinaryDigits(exponent);
        // The bit under k is worth 2^k.
        List<string> places = Enumerable.Range(0, digits.Count).Reverse().Select(k => k.ToString()).ToList();
        TracedGrid bits = t.Grid("bits of " + name,
            JsonSerializer.SerializeToElement(new { values = new[] { digits }, row_labels = new[] { name }, col_labels = places }));
        long result = 1 % modulus;
        long square = value % modulus; // the base to the power 1, then 2, 4, 8, ...
        t.Set("result", result);
        t.Set("square", square);
        for (int i = digits.Count - 1; i >= 0; i--) // from the least significant bit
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

    public static void Run(JsonElement input, Tracer t)
    {
        (TracedGrid key, int n, int e, int d) = MakeKey(input.GetProperty("p").GetInt32(),
            input.GetProperty("q").GetInt32(), input.GetProperty("e").GetInt32(), t);
        if (input.TryGetProperty("message", out JsonElement given))
        {
            int message = given.GetInt32();
            t.Set("message", message);
            t.Note($"Encrypt {message}: raise it to the power e = {e}, modulo n. Anyone with the public key can");
            key.Get(0, E);
            int cipher = PowerMod(message, e, n, "e", t);
            t.Set("ciphertext", cipher);
            t.Note($"Decrypt {cipher}: raise it to the power d = {d}, modulo n. Only the holder of d can");
            key.Get(0, D);
            int plain = PowerMod(cipher, d, n, "d", t);
            t.Set("decrypted", plain);
            t.Note($"{message} to the power e·d is {plain} again, modulo n: the message is back");
        }
        else
        {
            int digest = input.GetProperty("digest").GetInt32();
            t.Set("digest", digest);
            t.Note($"Sign {digest}: raise it to the power d = {d}, modulo n. Only the holder of d can");
            key.Get(0, D);
            int signature = PowerMod(digest, d, n, "d", t);
            t.Set("signature", signature);
            t.Note($"Check {signature}: raise it to the power e = {e}, modulo n. Anyone with the public key can");
            key.Get(0, E);
            int check = PowerMod(signature, e, n, "e", t);
            t.Set("checked", check);
            if (check == digest)
            {
                t.Note($"The check gives {digest} back: the signature was made with d");
            }
            else
            {
                t.Note($"The check gives {check}, not {digest}: the signature is not valid");
            }
        }
    }
}
