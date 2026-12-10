// The k-th smallest of two sorted arrays: compare the (k/2)-th candidates of each and discard up to k/2
// values that cannot be the answer, until k is 1 or one array runs out.
using System.Text.Json;
using Algoviz;

namespace Topics.Searching;

public static class KthOfTwoSortedArrays
{
    /// <summary>Return the k-th smallest value (k from 1) of the sorted arrays a and b together.</summary>
    public static int KthSmallest(TracedArray a, TracedArray b, Tracer t, int k)
    {
        int i = 0; // a[..i-1] and b[..j-1] are discarded: all of them are among the k-1 smallest
        int j = 0;
        t.Set("k", k);
        a.Range("candidates", i, a.Length - 1);
        b.Range("candidates", j, b.Length - 1);
        while (true)
        {
            if (i == a.Length)
            {
                t.Note($"a is used up: the answer is the {Ordinal(k)} value left in b");
                b.Mark(j + k - 1, "path");
                return b.Get(j + k - 1);
            }
            if (j == b.Length)
            {
                t.Note($"b is used up: the answer is the {Ordinal(k)} value left in a");
                a.Mark(i + k - 1, "path");
                return a.Get(i + k - 1);
            }
            if (k == 1)
            {
                int front = a.Get(i);
                int other = b.Get(j);
                t.Note("k is 1: the answer is the smaller of the two front values");
                if (front <= other)
                {
                    a.Mark(i, "path");
                    return front;
                }
                b.Mark(j, "path");
                return other;
            }
            int half = k / 2;
            // Look k/2 values into each array, or at its last value if it is shorter.
            int p = Math.Min(i + half, a.Length) - 1;
            int q = Math.Min(j + half, b.Length) - 1;
            a.Pointer("probe", p);
            b.Pointer("probe", q);
            int x = a.Get(p);
            int y = b.Get(q);
            if (x <= y)
            {
                // Only a[i..p-1] and values in b[j..q-1] can come before a[p]: at most k - 2 of them, so a[p]
                // and everything before it are among the k - 1 smallest and none of them is the k-th.
                t.Note($"{x} <= {y}: a[{i}..{p}] are all among the smallest {k - 1}; discard them");
                for (int s = i; s <= p; s++)
                {
                    a.Mark(s, "rejected");
                }
                k -= p - i + 1;
                i = p + 1;
                a.Range("candidates", i, a.Length - 1);
            }
            else
            {
                t.Note($"{y} < {x}: b[{j}..{q}] are all among the smallest {k - 1}; discard them");
                for (int s = j; s <= q; s++)
                {
                    b.Mark(s, "rejected");
                }
                k -= q - j + 1;
                j = q + 1;
                b.Range("candidates", j, b.Length - 1);
            }
            t.Set("k", k);
            a.Pointer("probe", -1);
            b.Pointer("probe", -1);
        }
    }

    /// <summary>1st, 2nd, 3rd, 4th, ..., 11th, 12th, 13th, ..., 21st.</summary>
    public static string Ordinal(int k)
    {
        if (k % 100 is 11 or 12 or 13)
        {
            return $"{k}th";
        }
        return (k % 10) switch
        {
            1 => $"{k}st",
            2 => $"{k}nd",
            3 => $"{k}rd",
            _ => $"{k}th",
        };
    }

    public static void Run(JsonElement input, Tracer t)
    {
        TracedArray a = t.Array("a", input.GetProperty("a"));
        TracedArray b = t.Array("b", input.GetProperty("b"));
        KthSmallest(a, b, t, input.GetProperty("k").GetInt32());
    }
}
