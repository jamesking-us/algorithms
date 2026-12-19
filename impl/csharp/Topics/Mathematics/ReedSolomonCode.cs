// Reed-Solomon code over a small prime field. The k data symbols are the values of a polynomial of
// degree below k at x = 0, 1, ..., k - 1; the sender adds its values at more points, n in all. Any k
// of the n symbols fix the polynomial, so the receiver rebuilds the lost ones by Lagrange
// interpolation. All arithmetic is modulo the prime, where dividing means multiplying by an inverse.
using System.Text.Json;
using Algoviz;

namespace Topics.Mathematics;

/// <summary>One block of n symbols modulo p, of which the first k are the data.</summary>
public sealed class ReedSolomonCode
{
    private const int Sent = 0, Received = 1, Decoded = 2; // rows of the symbols table
    private const int X = 0, Y = 1, Numerator = 2, Denominator = 3, InverseColumn = 4, Term = 5; // interpolation columns

    private readonly int _p;
    private readonly int _k;
    private readonly int _n;
    private readonly Tracer _t;
    private readonly TracedGrid _symbols;
    private readonly TracedGrid _work;
    private List<int> _xs = []; // the k points the polynomial is being drawn through
    private List<int> _ys = [];

    public ReedSolomonCode(int p, int k, int n, Tracer t)
    {
        _p = p;
        _k = k;
        _n = n;
        _t = t;
        _symbols = t.Table("symbols", ["sent", "received", "decoded"], Enumerable.Range(0, n).Select(x => $"x={x}").ToList());
        _work = t.Table("interpolation", Enumerable.Range(0, k).Select(j => $"point {j + 1}").ToList(),
            ["x", "y", "numerator", "denominator", "inverse", "term"]);
    }

    /// <summary>The number b with a * b = 1 (mod p), by the extended Euclidean algorithm. a is not a multiple of p.</summary>
    public static int Inverse(int a, int p)
    {
        int rOld = a, r = p;
        int sOld = 1, s = 0; // rOld = sOld * a (mod p) and r = s * a (mod p) throughout
        while (r != 0)
        {
            int q = rOld / r;
            (rOld, r) = (r, rOld - q * r);
            (sOld, s) = (s, sOld - q * s);
        }
        return (sOld % p + p) % p;
    }

    /// <summary>Take the symbols of a row at the k positions xs as the points that fix the polynomial.</summary>
    private void UsePoints(int row, List<int> xs)
    {
        _xs = xs;
        _ys = [];
        for (int j = 0; j < xs.Count; j++)
        {
            int x = xs[j];
            int y = _symbols.Get(row, x);
            _ys.Add(y);
            _work.Set(j, X, x);
            _work.Set(j, Y, y);
        }
    }

    /// <summary>The value at x of the one polynomial of degree below k through the k points, by Lagrange's formula:
    /// the sum over the points j of y_j times the product of (x - x_m) / (x_j - x_m) over the other points m.</summary>
    private int Evaluate(int x)
    {
        int p = _p;
        int total = 0;
        for (int j = 0; j < _k; j++)
        {
            int numerator = 1;
            int denominator = 1;
            for (int m = 0; m < _k; m++)
            {
                if (m != j)
                {
                    numerator = numerator * ((x - _xs[m] + p) % p) % p;
                    denominator = denominator * ((_xs[j] - _xs[m] + p) % p) % p;
                }
            }
            int inv = Inverse(denominator, p);
            int term = _ys[j] * numerator % p * inv % p;
            _work.Set(j, Numerator, numerator);
            _work.Set(j, Denominator, denominator);
            _work.Set(j, InverseColumn, inv);
            _work.Set(j, Term, term);
            total = (total + term) % p;
        }
        return total;
    }

    /// <summary>The n symbols to send: the data, then the polynomial's values at x = k, ..., n - 1.</summary>
    public int[] Encode(IReadOnlyList<int> data)
    {
        for (int x = 0; x < _k; x++)
        {
            _symbols.Set(Sent, x, data[x]);
        }
        UsePoints(Sent, Enumerable.Range(0, _k).ToList());
        for (int x = _k; x < _n; x++)
        {
            int value = Evaluate(x);
            _symbols.Set(Sent, x, value);
        }
        return Enumerable.Range(0, _n).Select(x => _symbols.Value(Sent, x)).ToArray();
    }

    /// <summary>Copy the block to the receiver. Erased symbols arrive as gaps; corrupted ones arrive changed,
    /// unannounced.</summary>
    public void Transmit(IReadOnlyList<int> erased, IEnumerable<(int X, int Value)> corrupted)
    {
        for (int x = 0; x < _n; x++)
        {
            if (erased.Contains(x))
            {
                _symbols.SetText(Received, x, "?");
                _symbols.Mark(Received, x, "frontier");
            }
            else
            {
                _symbols.Set(Received, x, _symbols.Value(Sent, x));
            }
        }
        foreach ((int x, int value) in corrupted)
        {
            _symbols.Set(Received, x, value);
            _symbols.Mark(Received, x, "target");
        }
    }

    /// <summary>Rebuild the data from the symbols that arrived. Returns "ok", "too few" or "inconsistent", and the
    /// data (empty when too few symbols arrived; not to be trusted when the symbols are inconsistent).</summary>
    public (string Status, int[] Data) Decode(IReadOnlyList<int> erased)
    {
        List<int> survivors = Enumerable.Range(0, _n).Where(x => !erased.Contains(x)).ToList();
        if (survivors.Count < _k)
        {
            _t.Note($"Only {survivors.Count} symbols arrived, and {_k} are needed. Through {survivors.Count} points "
                + $"there are many polynomials of degree below {_k}: the data cannot be recovered");
            return ("too few", []);
        }
        List<int> used = survivors.GetRange(0, _k);
        List<int> spare = survivors.GetRange(_k, survivors.Count - _k);
        UsePoints(Received, used);
        for (int x = 0; x < _k; x++)
        {
            int at = used.IndexOf(x);
            if (at >= 0)
            {
                _symbols.Set(Decoded, x, _ys[at]);
            }
            else
            {
                int value = Evaluate(x);
                _symbols.Set(Decoded, x, value);
                _symbols.Mark(Decoded, x, "done");
            }
        }
        // Every further symbol that arrived must lie on the same polynomial.
        bool consistent = true;
        foreach (int x in spare)
        {
            int value = Evaluate(x);
            _symbols.Set(Decoded, x, value);
            if (value == _symbols.Get(Received, x))
            {
                _symbols.Mark(Decoded, x, "visited");
            }
            else
            {
                _symbols.Mark(Decoded, x, "path");
                consistent = false;
            }
        }
        int[] data = Enumerable.Range(0, _k).Select(x => _symbols.Value(Decoded, x)).ToArray();
        if (!consistent)
        {
            _t.Note($"The symbols that arrived do not lie on one polynomial of degree below {_k}: at least one is "
                + "wrong. Finding which one takes more machinery than interpolation");
            return ("inconsistent", data);
        }
        return ("ok", data);
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("frontier", "Erased");
        t.Legend("target", "Corrupted in transit");
        t.Legend("done", "Recovered");
        t.Legend("visited", "Spare symbol agrees");
        t.Legend("path", "Spare symbol disagrees");
        int[] data = input.GetProperty("data").EnumerateArray().Select(v => v.GetInt32()).ToArray();
        int[] erased = input.GetProperty("erased").EnumerateArray().Select(v => v.GetInt32()).ToArray();
        List<(int X, int Value)> corrupted =
            input.GetProperty("corrupted").EnumerateArray().Select(pair => (pair[0].GetInt32(), pair[1].GetInt32())).ToList();
        int prime = input.GetProperty("prime").GetInt32();
        int n = input.GetProperty("n").GetInt32();
        var code = new ReedSolomonCode(prime, data.Length, n, t);
        t.Set("modulus", prime);
        t.Note($"The {data.Length} data symbols are the polynomial's values at x = 0 to {data.Length - 1}. "
            + $"Interpolate to get its values at x = {data.Length} to {n - 1}");
        code.Encode(data);
        code.Transmit(erased, corrupted);
        if (erased.Length <= n - data.Length)
        {
            t.Note($"Draw the polynomial through the first {data.Length} symbols that arrived, and read off the rest");
        }
        (string status, int[] decoded) = code.Decode(erased);
        if (status == "ok")
        {
            if (!decoded.SequenceEqual(data))
            {
                t.Note("Nothing disagrees, but the data is wrong: too many symbols were corrupted for the spares to notice");
            }
            else if (erased.Length == n - data.Length)
            {
                t.Note("The data is recovered. No spare symbol is left, so a corrupted one would have gone unnoticed");
            }
            else
            {
                t.Note("The data is recovered, and every spare symbol agrees with the polynomial");
            }
        }
    }
}
